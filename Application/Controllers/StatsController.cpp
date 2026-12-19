#include "StatsController.h"

#include "Services/StoreRunner.h"

#include <QLocale>

#include <algorithm>

namespace tempest {
namespace {

constexpr int kTopItems = 10;
constexpr int kMostMonths = 24;

} // namespace

StatsController::StatsController(StoreRunner &runner, QObject *parent) : QObject(parent), m_runner(runner) {}

void StatsController::setRange(Range range)
{
    if (range == m_range)
        return;
    m_range = range;
    emit rangeChanged();
    reload();
}

void StatsController::setActive(bool active)
{
    if (active == m_active)
        return;
    m_active = active;
    emit activeChanged();
    reload();
}

void StatsController::reload()
{
    if (!m_active)
        return;
    const QDate today = QDate::currentDate();
    const qint64 since = m_range == AllTime ? 0 : barsFor(m_range, today).constFirst().start.startOfDay().toMSecsSinceEpoch();
    m_runner.query(
        this, [since](IStore &store) { return store.user().listeningStats(since, kTopItems); },
        [this, range = m_range, today](const ListeningStats &stats) {
            if (range != m_range)
                return;
            m_stats = stats;
            m_bars = barsFor(range, today,
                             stats.plays.isEmpty() ? QDate()
                                                   : QDateTime::fromMSecsSinceEpoch(stats.plays.constFirst().startedAtMs).date());
            fill(m_bars, stats.plays);
            emit changed();
        });
}

QList<StatsController::Bar> StatsController::barsFor(Range range, QDate today, QDate firstPlay)
{
    const QLocale locale;
    QList<Bar> bars;
    if (range == Week || range == Month) {
        for (int back = range == Week ? 6 : 29; back >= 0; --back) {
            const QDate day = today.addDays(-back);
            bars.append({day, range == Week ? locale.dayName(day.dayOfWeek(), QLocale::ShortFormat) : QString::number(day.day()),
                         locale.toString(day, QLocale::LongFormat)});
        }
        return bars;
    }
    const QDate month(today.year(), today.month(), 1);
    int months = 12;
    if (range == AllTime && firstPlay.isValid()) {
        months = std::max(12, (today.year() - firstPlay.year()) * 12 + today.month() - firstPlay.month() + 1);
        if (months > kMostMonths) {
            for (int year = firstPlay.year(); year <= today.year(); ++year)
                bars.append({QDate(year, 1, 1), QString::number(year), QString::number(year)});
            return bars;
        }
    }
    for (int back = months - 1; back >= 0; --back) {
        const QDate start = month.addMonths(-back);
        bars.append({start, locale.standaloneMonthName(start.month(), QLocale::ShortFormat),
                     locale.standaloneMonthName(start.month()) + u' ' + QString::number(start.year())});
    }
    return bars;
}

void StatsController::fill(QList<Bar> &bars, const QList<PlayedTime> &plays)
{
    for (const PlayedTime &play : plays) {
        const QDate day = QDateTime::fromMSecsSinceEpoch(play.startedAtMs).date();
        const auto after = std::ranges::upper_bound(bars, day, {}, &Bar::start);
        if (after != bars.begin())
            std::prev(after)->ms[int(play.source)] += play.playedMs;
    }
}

double StatsController::total(PlaySource source) const
{
    qint64 sum = 0;
    for (const PlayedTime &play : m_stats.plays) {
        if (play.source == source)
            sum += play.playedMs;
    }
    return double(sum);
}

QVariantList StatsController::bars() const
{
    QVariantList list;
    for (const Bar &bar : m_bars) {
        list.append(QVariantMap{{QStringLiteral("label"), bar.label},
                                {QStringLiteral("name"), bar.name},
                                {QStringLiteral("music"), double(bar.ms[int(PlaySource::Music)])},
                                {QStringLiteral("video"), double(bar.ms[int(PlaySource::Video)])},
                                {QStringLiteral("youTube"), double(bar.ms[int(PlaySource::YouTube)])}});
    }
    return list;
}

QVariantList StatsController::listOf(const QList<RankedItem> &items)
{
    QVariantList list;
    for (const RankedItem &item : items) {
        list.append(QVariantMap{{QStringLiteral("title"), item.title},
                                {QStringLiteral("subtitle"), item.subtitle},
                                {QStringLiteral("artworkKey"), item.artworkKey},
                                {QStringLiteral("trackId"), item.trackId},
                                {QStringLiteral("plays"), item.plays},
                                {QStringLiteral("playedMs"), double(item.playedMs)}});
    }
    return list;
}

void StatsController::playTrack(int row)
{
    if (row < 0 || row >= m_stats.tracks.size() || m_stats.tracks.at(row).trackId.isEmpty())
        return;
    QStringList ids;
    for (const RankedItem &item : std::as_const(m_stats.tracks)) {
        if (!item.trackId.isEmpty())
            ids.append(item.trackId);
    }
    m_runner.query(
        this, [ids](IStore &store) { return store.user().tracksById(ids); },
        [this, id = m_stats.tracks.at(row).trackId](const QList<TrackItem> &tracks) {
            const auto chosen = std::ranges::find(tracks, id, &TrackItem::id);
            if (chosen != tracks.cend()) // Its file may be gone.
                emit playRequested(tracks, int(chosen - tracks.cbegin()));
        });
}

} // namespace tempest
