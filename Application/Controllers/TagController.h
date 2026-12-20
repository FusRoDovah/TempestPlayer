#pragma once

#include "Library/IMediaFiles.h"
#include "Library/ITagWriter.h"

#include <QObject>
#include <QUrl>
#include <QVariantMap>

#include <functional>

namespace tempest {

class StoreRunner;

/// Edits what the music files of one or more library tracks say about
/// themselves. Only fields the user changed are written.
class TagController : public QObject {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    /// The fields as texts: title, artists, albumArtist, album, genres, year,
    /// trackNumber, discNumber. Several names are separated by "; ".
    Q_PROPERTY(QVariantMap values READ values NOTIFY changed)
    /// The names of the fields that differ between the tracks; their text is empty.
    Q_PROPERTY(QStringList mixed READ mixed NOTIFY changed)
    Q_PROPERTY(QUrl cover READ cover NOTIFY coverChanged)
    Q_PROPERTY(bool coverMixed READ isCoverMixed NOTIFY coverChanged)
    Q_PROPERTY(bool coverEdited READ isCoverEdited NOTIFY coverChanged)
    Q_PROPERTY(bool saving READ isSaving NOTIFY savingChanged)
    Q_PROPERTY(int savedCount READ savedCount NOTIFY savingChanged)

public:
    struct Services {
        StoreRunner &runner;
        IMediaFiles &files;
        ITagWriter &writer;
        std::function<QUrl(const QString &key)> artworkUrl;
    };

    /// The services must outlive the controller.
    explicit TagController(Services services, QObject *parent = nullptr);

    int count() const { return static_cast<int>(m_tracks.size()); }
    QVariantMap values() const { return m_values; }
    QStringList mixed() const { return m_mixed; }
    QUrl cover() const { return m_cover; }
    bool isCoverMixed() const { return m_coverMixed; }
    bool isCoverEdited() const { return m_newCover.has_value(); }
    bool isSaving() const { return m_saving; }
    int savedCount() const { return m_savedCount; }

    /// Reads the files; loaded() follows.
    Q_INVOKABLE void edit(const QStringList &trackIds);
    Q_INVOKABLE void chooseCover(const QUrl &picture);
    Q_INVOKABLE void removeCover();
    /// Writes what differs from `values` into the files.
    Q_INVOKABLE void save(const QVariantMap &values);

signals:
    void changed();
    void coverChanged();
    void savingChanged();
    void loaded();
    /// All files were tried. Some of them may have been changed.
    void finished();
    void notice(const QString &text);

private:
    struct Track {
        QString path;
        QVariantMap values;
        QString artworkKey;
    };

    void show(const QList<Track> &tracks);
    void finish(int tried, const QList<TagWriteResult> &failures);

    Services m_services;
    QList<Track> m_tracks;
    QVariantMap m_values;
    QStringList m_mixed;
    QUrl m_cover;
    bool m_coverMixed = false;
    std::optional<QByteArray> m_newCover;
    int m_request = 0;
    bool m_saving = false;
    int m_savedCount = 0;
};

} // namespace tempest
