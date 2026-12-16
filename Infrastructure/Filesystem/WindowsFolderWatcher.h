#pragma once

#include "Library/IFolderWatcher.h"

#include <memory>
#include <vector>

namespace tempest {

/// Uses one Windows notification per folder, which covers all its subfolders.
class WindowsFolderWatcher final : public IFolderWatcher {
public:
    explicit WindowsFolderWatcher(QObject *parent = nullptr);
    ~WindowsFolderWatcher() override;

    void watch(const QStringList &folders) override;

private:
    class Watch;
    std::vector<std::unique_ptr<Watch>> m_watches;
};

} // namespace tempest
