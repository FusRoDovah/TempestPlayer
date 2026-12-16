#pragma once

#include "Database.h"

#include <QList>

namespace tempest {

struct Migration {
    int version = 0;
    QString sql;
};

/// The migrations built into the application, in order.
QList<Migration> builtInMigrations();

int schemaVersion(Database &database);

/// Applies every migration newer than the database. Each one runs in its own
/// transaction, so a failure leaves the last good version in place.
///
/// An existing database is first copied to backupPath, unless that is empty.
/// Throws DatabaseError if a migration fails or the database was written by a
/// newer version of the application.
void migrate(Database &database, const QList<Migration> &migrations, const QString &backupPath = {});

} // namespace tempest
