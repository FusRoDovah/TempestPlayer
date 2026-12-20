#include "Controllers/PresenceController.h"

#include "Controllers/PlaybackController.h"
#include "Playback/YouTubeLink.h"

#include <QDateTime>

namespace tempest {
namespace {

const QString kEnabledKey = QStringLiteral("discord.enabled");
const QString kHideTitlesKey = QStringLiteral("discord.hideTitles");
const QString kFindCoversKey = QStringLiteral("discord.findCovers");
const QString kAsGameKey = QStringLiteral("discord.asGame");
// Discord accepts about five changes in 20 seconds.
constexpr qint64 kFewestMsBetween = 4'000;
constexpr qint64 kToleranceMs = 2'000;

} // namespace

PresenceController::PresenceController(PlaybackController &player, IPresence &presence, ISettingsStore &settings,
                                       Switch connect, Clock clock, ICoverFinder *covers, QObject *parent)
    : QObject(parent), m_player(player), m_presence(presence), m_settings(settings), m_connect(std::move(connect)),
      m_clock(clock ? std::move(clock) : Clock(&QDateTime::currentMSecsSinceEpoch)),
      m_covers(covers),
      m_enabled(settings.value(kEnabledKey, false).toBool()),
      m_hideTitles(settings.value(kHideTitlesKey, false).toBool()),
      m_findCovers(settings.value(kFindCoversKey, true).toBool()),
      m_asGame(settings.value(kAsGameKey, true).toBool())
{
    m_later.setSingleShot(true);
    QObject::connect(&m_later, &QTimer::timeout, this, &PresenceController::send);
    QObject::connect(&presence, &IPresence::connectedChanged, this, &PresenceController::connectedChanged);
    for (const auto changed : {&PlaybackController::mediaChanged, &PlaybackController::titleChanged,
                               &PlaybackController::stateChanged, &PlaybackController::hasVideoChanged,
                               &PlaybackController::durationChanged, &PlaybackController::speedChanged}) {
        QObject::connect(&player, changed, this, &PresenceController::update);
    }
    QObject::connect(&player, &PlaybackController::positionChanged, this, &PresenceController::followPosition);
    m_connect(m_enabled);
    update();
}

void PresenceController::setEnabled(bool enabled)
{
    if (enabled == m_enabled)
        return;
    m_enabled = enabled;
    m_settings.setValue(kEnabledKey, enabled);
    if (!enabled)
        m_presence.setActivity(std::nullopt);
    m_connect(enabled);
    emit settingsChanged();
    update();
}

void PresenceController::setHideTitles(bool hide)
{
    if (hide == m_hideTitles)
        return;
    m_hideTitles = hide;
    m_settings.setValue(kHideTitlesKey, hide);
    emit settingsChanged();
    update();
}

void PresenceController::setFindCovers(bool find)
{
    if (find == m_findCovers)
        return;
    m_findCovers = find;
    m_settings.setValue(kFindCoversKey, find);
    emit settingsChanged();
    update();
}

void PresenceController::setAsGame(bool asGame)
{
    if (asGame == m_asGame)
        return;
    m_asGame = asGame;
    m_settings.setValue(kAsGameKey, asGame);
    emit settingsChanged();
    update();
}

void PresenceController::setEpisode(const std::optional<Episode> &episode)
{
    if (episode == m_episode)
        return;
    m_episode = episode;
    update();
}

// Empty if nothing should be searched for.
QString PresenceController::coverKey() const
{
    if (!m_covers || !m_findCovers || m_hideTitles || m_player.hasVideo() || !m_player.source().isLocalFile()
        || m_player.artist().isEmpty())
        return {};
    // The songs of an album share its cover.
    const QString album = m_player.album();
    return m_player.artist() + u'\n' + (album.isEmpty() ? m_player.title() : album);
}

void PresenceController::findCover()
{
    const QString key = coverKey();
    if (key.isEmpty() || key == m_searching || m_found.contains(key))
        return;
    m_searching = key;
    m_covers->find({m_player.artist(), m_player.album(), m_player.title()},
                   [this, key](const std::optional<QString> &address) {
        m_searching.clear();
        if (!address)
            return; // No connection, perhaps. Tried again with the next change.
        m_found.insert(key, *address);
        if (key == coverKey())
            update();
    });
}

std::optional<PresenceActivity> PresenceController::activity() const
{
    const PlaybackState state = m_player.state();
    if (!m_enabled || !m_player.hasMedia() || state == PlaybackState::Stopped || state == PlaybackState::Failed)
        return std::nullopt;
    // The Spotify app shows its songs on Discord by itself.
    if (m_player.source().scheme() == u"spotify")
        return std::nullopt;
    const bool video = m_player.hasVideo();
    const bool paused = state == PlaybackState::Paused;
    PresenceActivity activity{.kind = video ? PresenceActivity::Kind::Watching : PresenceActivity::Kind::Listening};
    activity.asGame = m_asGame;
    if (m_hideTitles) {
        activity.details = video ? tr("Watching a video") : tr("Listening to music");
        activity.state = paused ? tr("Paused") : QString();
    } else if (m_episode) {
        activity.details = m_episode->series;
        activity.state = paused ? tr("%1 · Paused").arg(m_episode->text) : m_episode->text;
        activity.imageUrl = m_episode->imageUrl;
    } else {
        activity.details = m_player.title();
        activity.state = paused ? tr("Paused") : m_player.artist();
        // Only public pictures can be shown; local covers stay on this computer.
        if (const std::optional<YouTubeLink> link = YouTubeLink::parse(m_player.source()); link && !link->videoId.isEmpty())
            activity.imageUrl = QStringLiteral("https://i.ytimg.com/vi/%1/hqdefault.jpg").arg(link->videoId);
        else if (const QString key = coverKey(); !key.isEmpty())
            activity.imageUrl = m_found.value(key);
    }
    if (!paused) {
        const double speed = m_player.speed() > 0 ? m_player.speed() : 1.0;
        activity.startMs = m_clock() - qRound64(double(m_player.position()) / speed);
        if (m_player.duration() > 0)
            activity.endMs = activity.startMs + qRound64(double(m_player.duration()) / speed);
    }
    return activity;
}

void PresenceController::followPosition()
{
    // Only jumps matter; Discord counts the seconds by itself.
    const std::optional<PresenceActivity> now = activity();
    if (now && now->startMs > 0 && qAbs(now->startMs - m_expectedStartMs) > kToleranceMs)
        update();
}

void PresenceController::update()
{
    const std::optional<PresenceActivity> next = activity();
    if (next)
        findCover();
    m_expectedStartMs = next ? next->startMs : 0;
    const auto same = [&] {
        if (!m_hasSent || next.has_value() != m_sent.has_value())
            return false;
        if (!next)
            return true;
        PresenceActivity a = *next;
        PresenceActivity b = *m_sent;
        const bool closeEnough = qAbs(a.startMs - b.startMs) <= kToleranceMs && qAbs(a.endMs - b.endMs) <= kToleranceMs
                              && (a.startMs == 0) == (b.startMs == 0);
        a.startMs = b.startMs = a.endMs = b.endMs = 0;
        return closeEnough && a == b;
    };
    if (same()) {
        m_later.stop();
        return;
    }
    const qint64 wait = m_sinceSent.isValid() ? kFewestMsBetween - m_sinceSent.elapsed() : 0;
    if (wait <= 0)
        send();
    else if (!m_later.isActive())
        m_later.start(int(wait));
}

void PresenceController::send()
{
    m_later.stop();
    m_sent = activity(); // The newest state, also if this waited.
    m_hasSent = true;
    m_expectedStartMs = m_sent ? m_sent->startMs : 0;
    m_sinceSent.start();
    m_presence.setActivity(m_sent);
}

} // namespace tempest
