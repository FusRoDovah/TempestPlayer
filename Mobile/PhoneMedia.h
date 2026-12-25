#pragma once

#include <QObject>
#include <QVariantList>

namespace tempest {

/// Whether the app may read the music and videos on the phone, and where they
/// can be.
class PhoneMedia : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool music READ music NOTIFY changed)
    Q_PROPERTY(bool videos READ videos NOTIFY changed)
    /// Asked in vain: from now on only Android's settings can allow it.
    Q_PROPERTY(bool musicRefused READ musicRefused NOTIFY changed)
    Q_PROPERTY(bool videosRefused READ videosRefused NOTIFY changed)

public:
    explicit PhoneMedia(QObject *parent = nullptr);

    bool music() const { return m_music.allowed; }
    bool videos() const { return m_videos.allowed; }
    bool musicRefused() const { return m_music.refused; }
    bool videosRefused() const { return m_videos.refused; }

    Q_INVOKABLE void askForMusic();
    Q_INVOKABLE void askForVideos();
    Q_INVOKABLE void openSettings();
    /// Folders to choose from, on the phone and on memory cards, as objects
    /// with a name and a path.
    Q_INVOKABLE QVariantList folders() const;
    /// Those that usually hold music and videos.
    QStringList usualFolders() const;

signals:
    void changed();

private:
    struct Access {
        QString permission;
        bool allowed = false;
        bool asked = false;
        bool refused = false;
    };
    void look();
    void ask(Access &access);

    Access m_music;
    Access m_videos;
};

} // namespace tempest
