#include "Controllers/LyricsController.h"

#include "Controllers/PlaybackController.h"
#include "Lyrics/LatinReading.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QThreadPool>

#include <algorithm>

namespace tempest {
namespace {

const QString kOnlineKey = QStringLiteral("lyrics.online");
const QString kReadingsKey = QStringLiteral("lyrics.readings");
constexpr qint64 kLargestFile = 1024 * 1024;

QString lyricsNextTo(const QString &path)
{
    const QFileInfo song(path);
    QFile file(song.dir().filePath(song.completeBaseName() + QStringLiteral(".lrc")));
    if (file.size() > kLargestFile || !file.open(QIODevice::ReadOnly))
        return {};
    return decodeLyrics(file.readAll());
}

QString languageOf(const QList<LyricLine> &lines)
{
    bool hasHan = false;
    for (const LyricLine &line : lines) {
        for (const QChar c : line.text) {
            switch (c.script()) {
            case QChar::Script_Hiragana:
            case QChar::Script_Katakana: return QStringLiteral("ja");
            case QChar::Script_Hangul: return QStringLiteral("ko");
            case QChar::Script_Han: hasHan = true; break;
            default: break;
            }
        }
    }
    return hasHan ? QStringLiteral("zh") : QString();
}

QString readingOf(const QString &text)
{
    QStringList readings;
    for (const QString &line : text.split(u'\n')) {
        if (const QString reading = latinReading(line); !reading.isEmpty())
            readings.append(reading);
    }
    return readings.join(u'\n');
}

} // namespace

LyricsController::LyricsController(PlaybackController &player, ISettingsStore &settings, ReadTags readTags, ILyricsFinder &finder,
                                   QObject *parent)
    : QObject(parent), m_player(player), m_settings(settings), m_readTags(std::move(readTags)), m_finder(finder),
      m_online(settings.value(kOnlineKey, false).toBool()), m_showReadings(settings.value(kReadingsKey, true).toBool())
{
    connect(&player, &PlaybackController::mediaChanged, this, &LyricsController::reset);
    connect(&player, &PlaybackController::positionChanged, this, &LyricsController::follow);
    connect(&player, &PlaybackController::durationChanged, this, [this] {
        if (m_waitsForDuration && m_player.duration() > 0)
            search();
    });
}

void LyricsController::setWatching(bool watching)
{
    if (watching == m_watching)
        return;
    m_watching = watching;
    emit watchingChanged();
    if (m_state == Idle)
        load();
}

void LyricsController::setOnline(bool online)
{
    if (online == m_online)
        return;
    m_online = online;
    m_settings.setValue(kOnlineKey, online);
    emit settingsChanged();
    if (online ? m_state == Missing : m_state == Loading)
        reset();
}

void LyricsController::setShowReadings(bool show)
{
    if (show == m_showReadings)
        return;
    m_showReadings = show;
    m_settings.setValue(kReadingsKey, show);
    emit settingsChanged();
}

void LyricsController::play(int index)
{
    if (!isTimed() || index < 0 || index >= m_lines.size())
        return;
    m_player.seek(m_lines.at(index).startMs);
    // The position follows later; the line is known now.
    if (index != m_current) {
        m_current = index;
        emit currentChanged();
    }
}

void LyricsController::retry()
{
    reset();
}

void LyricsController::reset()
{
    ++m_request;
    m_waitsForDuration = false;
    m_finder.cancel();
    setLines({}, false);
    setState(Idle);
    load();
}

void LyricsController::load()
{
    if (!m_watching || !m_player.hasMedia())
        return;
    setState(Loading);
    if (!m_player.source().isLocalFile())
        return search();
    // The disk may be asleep.
    QThreadPool::globalInstance()->start([guard = QPointer(this), request = m_request, readTags = m_readTags,
                                          path = m_player.source().toLocalFile()] {
        QString text = lyricsNextTo(path);
        if (parseLyrics(text).isEmpty() && readTags)
            text = readTags(path);
        QMetaObject::invokeMethod(QCoreApplication::instance(), [guard, request, text] {
            if (!guard || request != guard->m_request)
                return;
            parseLyrics(text).isEmpty() ? guard->search() : guard->show(text, false);
        });
    });
}

void LyricsController::search()
{
    m_waitsForDuration = false;
    // Videos and single files have no artist.
    if (!m_online || m_player.artist().isEmpty() || m_player.title().isEmpty())
        return setState(Missing);
    // Tells the versions of a song apart.
    if (m_player.duration() <= 0) {
        m_waitsForDuration = true;
        return;
    }
    m_finder.find({m_player.artist(), m_player.album(), m_player.title(), m_player.duration()},
                  [this](const std::optional<QString> &text) {
                      if (text)
                          show(*text, true);
                      else
                          setState(Failed);
                  });
}

void LyricsController::show(const QString &text, bool found)
{
    setLines(parseLyrics(text), found);
    setState(m_lines.isEmpty() ? Missing : Ready);
    follow();
}

void LyricsController::setLines(const QList<LyricLine> &lines, bool found)
{
    if (m_current != -1) {
        m_current = -1;
        emit currentChanged();
    }
    if (lines.isEmpty() && m_lines.isEmpty())
        return;
    m_lines = lines;
    m_isFound = found;
    m_language = languageOf(lines);
    m_hasReadings = false;
    m_list.clear();
    for (const LyricLine &line : lines) {
        const QString reading = readingOf(line.text);
        m_hasReadings |= !reading.isEmpty();
        m_list.append(QVariantMap{
            {QStringLiteral("text"), line.text},
            {QStringLiteral("reading"), reading},
            {QStringLiteral("startMs"), line.startMs},
        });
    }
    emit linesChanged();
}

void LyricsController::setState(State state)
{
    if (state == m_state)
        return;
    m_state = state;
    emit stateChanged();
}

void LyricsController::follow()
{
    if (!isTimed())
        return;
    const auto next = std::ranges::upper_bound(m_lines, m_player.position(), {}, &LyricLine::startMs);
    const int current = int(next - m_lines.begin()) - 1;
    if (current == m_current)
        return;
    m_current = current;
    emit currentChanged();
}

} // namespace tempest
