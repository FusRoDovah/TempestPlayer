#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <optional>

namespace tempest {

/// Something that was watched here, for a tracker such as TempestTrack.
struct WatchedVideo {
    QString path;     ///< Of a file; its name says what it is. Empty for a stream.
    QString series;   ///< Of a stream.
    int season = 0;   ///< Of a stream; 0 if not stated.
    int number = 0;   ///< Of a stream.
    bool finished = false; ///< Played to the end, not just marked.
    bool operator==(const WatchedVideo &) const = default;
};

/// What this side told the tracker last time, so that nothing is told twice.
struct WatchLinkState {
    QStringList videos; ///< All videos of the library.
    QStringList sent;   ///< Watched videos the tracker knows about.
    QStringList taken;  ///< Videos the tracker said are watched, already marked here.
    bool known = false; ///< False if nothing was told yet.
    bool operator==(const WatchLinkState &) const = default;
};

/// A program on this computer that tracks what the user watches. Both sides
/// only exchange files, so neither needs the other to run.
class IWatchTracker : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;

    virtual bool isInstalled() const = 0;
    /// Off: the tracker no longer gets the library, and stops answering.
    virtual void setConnected(bool connected) = 0;
    /// Without a time if it is not known when it was watched.
    virtual void send(const QList<WatchedVideo> &videos, const std::optional<QDateTime> &at) = 0;
    virtual WatchLinkState state() const = 0;
    virtual void setState(const WatchLinkState &state) = 0;
    /// The videos of the library that the tracker counts as watched.
    virtual QStringList watched() const = 0;

signals:
    void watchedChanged();
};

} // namespace tempest
