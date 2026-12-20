#include "AnimeList.h"

namespace tempest {
namespace {

enum Role { IdRole = Qt::UserRole, TitleRole, CoverRole, SeasonCountRole, EpisodeCountRole, WatchedCountRole };

} // namespace

QVariant AnimeListModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    const AnimeItem &anime = m_items.at(index.row());
    switch (role) {
    case IdRole: return anime.id;
    case TitleRole: return anime.title;
    case CoverRole: return anime.cover;
    case SeasonCountRole: return anime.seasonCount;
    case EpisodeCountRole: return anime.episodeCount;
    case WatchedCountRole: return anime.watchedCount;
    }
    return {};
}

QHash<int, QByteArray> AnimeListModel::roleNames() const
{
    return {
        {IdRole, "seriesId"},
        {TitleRole, "title"},
        {CoverRole, "cover"},
        {SeasonCountRole, "seasonCount"},
        {EpisodeCountRole, "episodeCount"},
        {WatchedCountRole, "watchedCount"},
    };
}

void AnimeListModel::merge(QList<AnimeItem> items)
{
    qsizetype known = 0;
    for (const AnimeItem &item : std::as_const(items)) {
        if (known < m_items.size() && m_items.at(known).id == item.id)
            ++known;
    }
    if (known == m_items.size()) {
        for (qsizetype row = 0; row < items.size(); ++row) {
            if (row < m_items.size() && m_items.at(row).id == items.at(row).id)
                continue;
            beginInsertRows({}, int(row), int(row));
            m_items.insert(row, items.at(row));
            endInsertRows();
        }
    }
    setItems(std::move(items));
}

} // namespace tempest
