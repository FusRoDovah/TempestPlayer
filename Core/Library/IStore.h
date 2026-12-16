#pragma once

#include "Library/ILibraryStore.h"
#include "Library/IUserStore.h"

namespace tempest {

/// One connection to the database. Belongs to one thread.
class IStore {
public:
    virtual ~IStore() = default;
    virtual ILibraryStore &library() = 0;
    virtual IUserStore &user() = 0;
};

} // namespace tempest
