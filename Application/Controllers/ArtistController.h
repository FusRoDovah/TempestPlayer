#pragma once

#include "Models/LibraryModels.h"

#include <QObject>
#include <QStringList>

namespace tempest {

class StoreRunner;

/// Everything the music library has by one artist.
class ArtistController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(QString artworkKey READ artworkKey NOTIFY changed)
    Q_PROPERTY(double durationMs READ durationMs NOTIFY changed)
    Q_PROPERTY(QAbstractItemModel *albums READ albums CONSTANT)
    /// By album, as they follow each other there.
    Q_PROPERTY(QAbstractItemModel *tracks READ tracks CONSTANT)

public:
    /// The runner must outlive the controller.
    explicit ArtistController(StoreRunner &runner, QObject *parent = nullptr);

    QString name() const { return m_name; }
    QString artworkKey() const;
    double durationMs() const;
    QAbstractItemModel *albums() { return &m_albums; }
    QAbstractItemModel *tracks() { return &m_tracks; }

    /// Emits opened() once the artist was found; does nothing if unknown.
    /// back() then returns to the present artist if that is kept.
    Q_INVOKABLE void open(const QString &name, bool keepPresent = false);
    /// Returns to the artist that was shown before, or returns false.
    Q_INVOKABLE bool back();
    /// Plays all songs, starting with the given one or, with -1, the first.
    Q_INVOKABLE void play(int row);
    Q_INVOKABLE QStringList trackIds() const;
    void reload();

signals:
    void changed();
    void opened();
    void playRequested(const QList<tempest::TrackItem> &tracks, int index);

private:
    enum class Step { Open, Follow, Refresh };
    void load(const QString &name, Step step);

    StoreRunner &m_runner;
    QString m_name;
    QStringList m_trail;
    GroupListModel m_albums;
    TrackListModel m_tracks;
    int m_request = 0;
};

} // namespace tempest
