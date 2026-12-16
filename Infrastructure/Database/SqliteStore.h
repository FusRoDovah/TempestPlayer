#pragma once

#include "Library/IStore.h"
#include "SqliteLibraryStore.h"
#include "SqliteUserStore.h"

namespace tempest {

class SqliteStore final : public IStore {
public:
    /// Creates the file or brings it to the current schema first. An older
    /// file is copied to backupPath before it changes.
    explicit SqliteStore(const QString &path, const QString &backupPath = {});

    ILibraryStore &library() override { return m_library; }
    IUserStore &user() override { return m_user; }

private:
    Database m_db;
    SqliteLibraryStore m_library{m_db};
    SqliteUserStore m_user{m_db};
};

} // namespace tempest
