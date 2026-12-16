#pragma once

#include "LibraryModels.h"

namespace tempest {

/// The tracks to play, in order, and which of them is current. Shuffling
/// rearranges the list itself, so it always shows what comes next.
class PlayQueue : public TrackListModel {
    Q_OBJECT
    /// The current track's row, or -1.
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(int count READ count NOTIFY contentChanged)
    Q_PROPERTY(qint64 totalMs READ totalMs NOTIFY contentChanged)

public:
    explicit PlayQueue(QObject *parent = nullptr);

    int currentIndex() const { return m_current; }
    int count() const { return static_cast<int>(m_items.size()); }
    qint64 totalMs() const;
    Q_INVOKABLE QStringList trackIds() const;
    bool isShuffled() const { return m_shuffled; }

    /// Replaces everything. If shuffled, the current track comes first.
    void replace(const QList<TrackItem> &tracks, int current);
    void append(const QList<TrackItem> &tracks);
    /// Adds the tracks right after the current one.
    void insertNext(const QList<TrackItem> &tracks);
    void move(int from, int to);
    /// Removing the current track makes the one before it current, so that
    /// the next one is what used to follow.
    void remove(int row);
    void clear();
    void setCurrentIndex(int row);
    /// Shuffles what follows the current track, or restores the old order.
    void setShuffled(bool shuffled);
    /// Treats the present order as already shuffled.
    void markShuffled(bool shuffled) { m_shuffled = shuffled; }

signals:
    void currentIndexChanged();
    /// Tracks were added, removed or rearranged.
    void contentChanged();

private:
    void insertAt(int row, const QList<TrackItem> &tracks, int order);
    void rearrange(const QList<qsizetype> &rows);
    void shuffleFollowing();

    // For each row, its place in the order without shuffling.
    QList<int> m_order;
    int m_current = -1;
    bool m_shuffled = false;
};

} // namespace tempest
