#include "WindowsFolderWatcher.h"

#include <QDir>
#include <QWinEventNotifier>

#include <qt_windows.h>

namespace tempest {

class WindowsFolderWatcher::Watch {
public:
    /// Takes over the notification handle.
    Watch(HANDLE handle, WindowsFolderWatcher *owner) : m_handle(handle), m_notifier(handle)
    {
        QObject::connect(&m_notifier, &QWinEventNotifier::activated, owner, [this, owner] {
            // Fails once the folder is gone; then there is nothing left to watch.
            if (!FindNextChangeNotification(m_handle))
                m_notifier.setEnabled(false);
            emit owner->changed();
        });
    }
    ~Watch()
    {
        m_notifier.setEnabled(false);
        FindCloseChangeNotification(m_handle);
    }
    Watch(const Watch &) = delete;
    Watch &operator=(const Watch &) = delete;

private:
    HANDLE m_handle;
    QWinEventNotifier m_notifier;
};

WindowsFolderWatcher::WindowsFolderWatcher(QObject *parent) : IFolderWatcher(parent) {}

WindowsFolderWatcher::~WindowsFolderWatcher() = default;

void WindowsFolderWatcher::watch(const QStringList &folders)
{
    m_watches.clear();
    for (const QString &folder : folders) {
        const std::wstring path = QDir::toNativeSeparators(folder).toStdWString();
        const HANDLE handle = FindFirstChangeNotificationW(
            path.c_str(), TRUE,
            FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_SIZE
                | FILE_NOTIFY_CHANGE_LAST_WRITE);
        if (handle != INVALID_HANDLE_VALUE)
            m_watches.push_back(std::make_unique<Watch>(handle, this));
    }
}

} // namespace tempest
