#include "SqliteStore.h"

#include "Migrator.h"

namespace tempest {

SqliteStore::SqliteStore(const QString &path, const QString &backupPath) : m_db(path)
{
    migrate(m_db, builtInMigrations(), backupPath);
}

} // namespace tempest
