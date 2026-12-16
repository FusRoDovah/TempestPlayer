#include "PlayQueue.h"

#include <QRandomGenerator>

#include <algorithm>
#include <numeric>

namespace tempest {

PlayQueue::PlayQueue(QObject *parent) : TrackListModel(parent) {}

qint64 PlayQueue::totalMs() const
{
    return std::accumulate(m_items.cbegin(), m_items.cend(), qint64(0),
                           [](qint64 sum, const TrackItem &track) { return sum + track.durationMs; });
}

QStringList PlayQueue::trackIds() const
{
    QStringList ids;
    for (const TrackItem &track : m_items)
        ids.append(track.id);
    return ids;
}

void PlayQueue::replace(const QList<TrackItem> &tracks, int current)
{
    beginResetModel();
    m_items = tracks;
    m_order.resize(tracks.size());
    std::iota(m_order.begin(), m_order.end(), 0);
    m_current = std::clamp(current, -1, count() - 1);
    endResetModel();
    if (m_shuffled)
        shuffleFollowing();
    emit currentIndexChanged();
    emit contentChanged();
}

void PlayQueue::append(const QList<TrackItem> &tracks)
{
    insertAt(count(), tracks, count());
}

void PlayQueue::insertNext(const QList<TrackItem> &tracks)
{
    insertAt(m_current + 1, tracks, m_current < 0 ? 0 : m_order.at(m_current) + 1);
}

void PlayQueue::insertAt(int row, const QList<TrackItem> &tracks, int order)
{
    if (tracks.isEmpty())
        return;
    const int added = static_cast<int>(tracks.size());
    beginInsertRows({}, row, row + added - 1);
    for (int &other : m_order) {
        if (other >= order)
            other += added;
    }
    for (int i = 0; i < added; ++i) {
        m_items.insert(row + i, tracks.at(i));
        m_order.insert(row + i, order + i);
    }
    endInsertRows();
    emit contentChanged();
}

void PlayQueue::move(int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= count() || to >= count())
        return;
    beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
    m_items.move(from, to);
    m_order.move(from, to);
    const int before = m_current;
    if (m_current == from)
        m_current = to;
    else if (from < m_current && to >= m_current)
        --m_current;
    else if (from > m_current && to <= m_current)
        ++m_current;
    if (!m_shuffled)
        std::iota(m_order.begin(), m_order.end(), 0);
    endMoveRows();
    if (m_current != before)
        emit currentIndexChanged();
    emit contentChanged();
}

void PlayQueue::remove(int row)
{
    if (row < 0 || row >= count())
        return;
    beginRemoveRows({}, row, row);
    const int order = m_order.at(row);
    m_items.removeAt(row);
    m_order.removeAt(row);
    for (int &other : m_order) {
        if (other > order)
            --other;
    }
    const bool moved = row <= m_current;
    if (moved)
        --m_current;
    endRemoveRows();
    if (moved)
        emit currentIndexChanged();
    emit contentChanged();
}

void PlayQueue::clear()
{
    replace({}, -1);
}

void PlayQueue::setCurrentIndex(int row)
{
    if (row == m_current || row < -1 || row >= count())
        return;
    m_current = row;
    emit currentIndexChanged();
}

void PlayQueue::setShuffled(bool shuffled)
{
    if (shuffled == m_shuffled)
        return;
    m_shuffled = shuffled;
    if (shuffled) {
        shuffleFollowing();
    } else {
        QList<qsizetype> rows(count());
        std::iota(rows.begin(), rows.end(), 0);
        std::ranges::sort(rows, {}, [this](qsizetype row) { return m_order.at(row); });
        rearrange(rows);
    }
    emit currentIndexChanged();
    emit contentChanged();
}

void PlayQueue::shuffleFollowing()
{
    QList<qsizetype> rows(count());
    std::iota(rows.begin(), rows.end(), 0);
    // Everything gets its turn, also what was listed before the current track.
    if (m_current > 0)
        rows.move(m_current, 0);
    std::shuffle(rows.begin() + (m_current >= 0 ? 1 : 0), rows.end(), *QRandomGenerator::global());
    rearrange(rows);
}

void PlayQueue::rearrange(const QList<qsizetype> &rows)
{
    beginResetModel();
    QList<TrackItem> items;
    QList<int> order;
    for (const qsizetype row : rows) {
        items.append(m_items.at(row));
        order.append(m_order.at(row));
    }
    m_current = static_cast<int>(rows.indexOf(m_current));
    m_items = std::move(items);
    m_order = std::move(order);
    endResetModel();
}

} // namespace tempest
