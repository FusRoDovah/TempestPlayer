#include "Migrator.h"

#include <QFile>
#include <QLoggingCategory>

namespace tempest {
namespace {

Q_LOGGING_CATEGORY(lcMigrator, "tempest.database.migrator")

// Not an SQLite result code; SQLite's own codes are positive.
constexpr int kMigrationError = -1;

QString readResource(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        throw DatabaseError(kMigrationError, QStringLiteral("Missing migration: %1").arg(path));
    return QString::fromUtf8(file.readAll());
}

void backUp(Database &database, const QString &path)
{
    // VACUUM INTO refuses to overwrite, so write beside the old backup first.
    const QString partial = path + QStringLiteral(".partial");
    QFile::remove(partial);
    Statement statement = database.prepare(QStringLiteral("VACUUM INTO ?"));
    statement.bind(1, partial).step();
    QFile::remove(path);
    if (!QFile::rename(partial, path))
        throw DatabaseError(kMigrationError, QStringLiteral("Could not write backup: %1").arg(path));
}

} // namespace

QList<Migration> builtInMigrations()
{
    return {
        {1, readResource(QStringLiteral(":/tempest/Migrations/001_initial.sql"))},
        {2, readResource(QStringLiteral(":/tempest/Migrations/002_history_source.sql"))},
        {3, readResource(QStringLiteral(":/tempest/Migrations/003_watched.sql"))},
        {4, readResource(QStringLiteral(":/tempest/Migrations/004_reread_artists.sql"))},
    };
}

int schemaVersion(Database &database)
{
    Statement statement = database.prepare(QStringLiteral("PRAGMA user_version"));
    statement.step();
    return static_cast<int>(statement.integer(0));
}

void migrate(Database &database, const QList<Migration> &migrations, const QString &backupPath)
{
    const int current = schemaVersion(database);
    const int latest = migrations.isEmpty() ? 0 : migrations.constLast().version;
    if (current > latest)
        throw DatabaseError(kMigrationError,
                            QStringLiteral("The library was created by a newer version of "
                                           "TempestPlayer (schema %1, supported %2)")
                                .arg(current)
                                .arg(latest));
    if (current == latest)
        return;
    if (current > 0 && !backupPath.isEmpty())
        backUp(database, backupPath);

    for (const Migration &migration : migrations) {
        if (migration.version <= current)
            continue;
        Transaction transaction(database);
        database.execute(migration.sql);
        if (database.prepare(QStringLiteral("PRAGMA foreign_key_check")).step())
            throw DatabaseError(kMigrationError,
                                QStringLiteral("Migration %1 broke a foreign key").arg(migration.version));
        database.execute(QStringLiteral("PRAGMA user_version = %1").arg(migration.version));
        transaction.commit();
        qCInfo(lcMigrator) << "Database is now at schema version" << migration.version;
    }
}

} // namespace tempest
