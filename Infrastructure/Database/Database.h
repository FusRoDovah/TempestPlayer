#pragma once

#include <QString>

#include <memory>
#include <stdexcept>

struct sqlite3;
struct sqlite3_stmt;

namespace tempest {

class DatabaseError : public std::runtime_error {
public:
    DatabaseError(int code, const QString &message);
    /// Extended SQLite result code.
    int code() const { return m_code; }

private:
    int m_code;
};

/// A prepared statement. Parameters count from 1 and columns from 0, as in
/// SQLite. Must not outlive the Database that created it.
class Statement {
public:
    Statement &bind(int index, const QString &value);
    Statement &bind(int index, qint64 value);
    Statement &bind(int index, double value);
    Statement &bindNull(int index);

    /// Returns true while there is a row to read.
    bool step();
    /// Makes the statement ready to run again and clears its parameters.
    void reset();

    bool isNull(int column) const;
    QString text(int column) const;
    qint64 integer(int column) const;
    double real(int column) const;

private:
    friend class Database;
    struct Finalizer {
        void operator()(sqlite3_stmt *statement) const;
    };
    explicit Statement(sqlite3_stmt *statement) : m_statement(statement) {}
    void check(int result) const;

    std::unique_ptr<sqlite3_stmt, Finalizer> m_statement;
};

/// One SQLite connection. Use it from one thread at a time; each thread that
/// needs the database opens its own. All failures throw DatabaseError.
class Database {
public:
    /// Opens or creates the file with foreign keys on and WAL journaling.
    explicit Database(const QString &path);

    Statement prepare(const QString &sql);
    /// Runs one or more statements and ignores any rows.
    void execute(const QString &sql);

private:
    struct Closer {
        void operator()(sqlite3 *connection) const;
    };
    std::unique_ptr<sqlite3, Closer> m_connection;
};

/// Rolls back on destruction unless commit() succeeded.
class Transaction {
public:
    explicit Transaction(Database &database);
    ~Transaction();
    Transaction(const Transaction &) = delete;
    Transaction &operator=(const Transaction &) = delete;

    void commit();

private:
    Database &m_database;
    bool m_open = true;
};

} // namespace tempest
