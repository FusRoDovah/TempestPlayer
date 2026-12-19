#include "Controllers/ChapterController.h"

#include "Controllers/PlaybackController.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace tempest {
namespace {

constexpr qint64 kJustBeganMs = 3'000;
constexpr qint64 kLargestInfoFile = 32 * 1024 * 1024;

/// yt-dlp names it after the video: "Name [id].mkv" gets "Name [id].info.json".
QList<Chapter> chaptersNextTo(const QString &path)
{
    const QFileInfo video(path);
    QFile info(video.dir().filePath(video.completeBaseName() + QStringLiteral(".info.json")));
    if (info.size() > kLargestInfoFile || !info.open(QIODevice::ReadOnly))
        return {};
    return chaptersFromInfoJson(info.readAll());
}

} // namespace

ChapterController::ChapterController(IPlaybackEngine &engine, PlaybackController &player, QObject *parent)
    : QObject(parent), m_engine(engine), m_player(player)
{
    connect(&engine, &IPlaybackEngine::chaptersChanged, this, &ChapterController::reload);
    connect(&player, &PlaybackController::mediaChanged, this, &ChapterController::reload);
    connect(&player, &PlaybackController::positionChanged, this, &ChapterController::follow);
}

QVariantList ChapterController::chapterList() const
{
    QVariantList list;
    for (int i = 0; i < m_chapters.size(); ++i) {
        const Chapter &chapter = m_chapters.at(i);
        const QString title = chapter.title.isEmpty() ? tr("Chapter %1").arg(i + 1) : chapter.title;
        list.append(QVariantMap{
            {QStringLiteral("text"), title},
            {QStringLiteral("value"), i},
            {QStringLiteral("startMs"), chapter.startMs},
        });
    }
    return list;
}

QVariantList ChapterController::starts() const
{
    QVariantList list;
    for (const Chapter &chapter : m_chapters)
        list.append(chapter.startMs);
    return list;
}

QString ChapterController::currentTitle() const
{
    if (m_current < 0)
        return {};
    const QString title = m_chapters.at(m_current).title;
    return title.isEmpty() ? tr("Chapter %1").arg(m_current + 1) : title;
}

void ChapterController::play(int index)
{
    if (index < 0 || index >= m_chapters.size())
        return;
    m_player.seek(m_chapters.at(index).startMs);
    // The position follows later; the chapter is known now.
    if (index != m_current) {
        m_current = index;
        emit currentChanged();
    }
}

QString ChapterController::next()
{
    if (m_current + 1 >= m_chapters.size())
        return {};
    play(m_current + 1);
    return currentTitle();
}

QString ChapterController::previous()
{
    if (m_current < 0)
        return {};
    const bool justBegan = m_player.position() - m_chapters.at(m_current).startMs <= kJustBeganMs;
    play(justBegan && m_current > 0 ? m_current - 1 : m_current);
    return currentTitle();
}

void ChapterController::reload()
{
    QList<Chapter> chapters = m_engine.chapters();
    if (chapters.isEmpty() && m_player.source().isLocalFile())
        chapters = chaptersNextTo(m_player.source().toLocalFile());
    if (chapters != m_chapters) {
        m_chapters = chapters;
        emit chaptersChanged();
    }
    m_current = -2; // Makes follow() announce the chapter.
    follow();
}

void ChapterController::follow()
{
    int current = -1;
    for (int i = 0; i < m_chapters.size() && m_chapters.at(i).startMs <= m_player.position(); ++i)
        current = i;
    if (current == m_current)
        return;
    m_current = current;
    emit currentChanged();
}

} // namespace tempest
