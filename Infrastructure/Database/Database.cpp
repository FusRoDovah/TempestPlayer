#include "Database.h"

#include <QLoggingCategory>

#include <sqlite3.h>

namespace tempest {
namespace {

Q_LOGGING_CATEGORY(lcDatabase, "tempest.database")

[[noreturn]] void throwLastError(sqlite3 *connection)
{
    throw DatabaseError(sqlite3_extended_errcode(connection),
                        QString::fromUtf8(sqlite3_errmsg(connection)));
}

} // namespace

DatabaseError::DatabaseError(int code, const QString &message)
    : std::runtime_error(message.toStdString()), m_code(code)
{
}

void Statement::Finalizer::operator()(sqlite3_stmt *statement) const
{
    sqlite3_finalize(statement);
}

void Statement::check(int result) const
{
    if (result != SQLITE_OK)
        throwLastError(sqlite3_db_handle(m_statement.get()));
}

Statement &Statement::bind(int index, const QString &value)
{
    const QByteArray utf8 = value.toUtf8();
    check(sqlite3_bind_text64(m_statement.get(), index, utf8.constData(),
                              static_cast<sqlite3_uint64>(utf8.size()), SQLITE_TRANSIENT,
                              SQLITE_UTF8));
    return *this;
}

Statement &Statement::bind(int index, qint64 value)
{
    check(sqlite3_bind_int64(m_statement.get(), index, value));
    return *this;
}

Statement &Statement::bind(int index, double value)
{
    check(sqlite3_bind_double(m_statement.get(), index, value));
    return *this;
}

Statement &Statement::bindNull(int index)
{
    check(sqlite3_bind_null(m_statement.get(), index));
    return *this;
}

bool Statement::step()
{
    const int result = sqlite3_step(m_statement.get());
    if (result == SQLITE_ROW)
        return true;
    if (result == SQLITE_DONE)
        return false;
    throwLastError(sqlite3_db_handle(m_statement.get()));
}

void Statement::reset()
{
    sqlite3_reset(m_statement.get());
    sqlite3_clear_bindings(m_statement.get());
}

bool Statement::isNull(int column) const
{
    return sqlite3_column_type(m_statement.get(), column) == SQLITE_NULL;
}

QString Statement::text(int column) const
{
    const auto *data = reinterpret_cast<const char *>(sqlite3_column_text(m_statement.get(), column));
    return QString::fromUtf8(data, sqlite3_column_bytes(m_statement.get(), column));
}

qint64 Statement::integer(int column) const
{
    return sqlite3_column_int64(m_statement.get(), column);
}

double Statement::real(int column) const
{
    return sqlite3_column_double(m_statement.get(), column);
}

void Database::Closer::operator()(sqlite3 *connection) const
{
    sqlite3_close_v2(connection);
}

Database::Database(const QString &path)
{
    sqlite3 *connection = nullptr;
    const int result = sqlite3_open_v2(
        path.toUtf8().constData(), &connection,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX, nullptr);
    m_connection.reset(connection);
    if (result != SQLITE_OK) {
        if (!connection)
            throw DatabaseError(result, QStringLiteral("Out of memory"));
        throwLastError(connection);
    }
    sqlite3_extended_result_codes(connection, 1);
    sqlite3_busy_timeout(connection, 5000);
    // Up to 64 MB of pages; the default of 2 MB makes large libraries slow.
    execute(QStringLiteral("PRAGMA cache_size = -65536"));
    execute(QStringLiteral("PRAGMA foreign_keys = ON;"
                           "PRAGMA journal_mode = WAL;"
                           "PRAGMA synchronous = NORMAL;"));
}

Statement Database::prepare(const QString &sql)
{
    const QByteArray utf8 = sql.toUtf8();
    sqlite3_stmt *statement = nullptr;
    if (sqlite3_prepare_v2(m_connection.get(), utf8.constData(), static_cast<int>(utf8.size()),
                           &statement, nullptr) != SQLITE_OK)
        throwLastError(m_connection.get());
    if (!statement)
        throw DatabaseError(SQLITE_MISUSE, QStringLiteral("The SQL text contains no statement"));
    return Statement(statement);
}

void Database::execute(const QString &sql)
{
    if (sqlite3_exec(m_connection.get(), sql.toUtf8().constData(), nullptr, nullptr, nullptr)
        != SQLITE_OK)
        throwLastError(m_connection.get());
}

Transaction::Transaction(Database &database) : m_database(database)
{
    m_database.execute(QStringLiteral("BEGIN IMMEDIATE"));
}

Transaction::~Transaction()
{
    if (!m_open)
        return;
    try {
        m_database.execute(QStringLiteral("ROLLBACK"));
    } catch (const DatabaseError &error) {
        // SQLite already rolled back by itself after some errors.
        qCDebug(lcDatabase) << "Rollback reported:" << error.what();
    }
}

void Transaction::commit()
{
    m_database.execute(QStringLiteral("COMMIT"));
    m_open = false;
}

} // namespace tempest
