#pragma once

#include "Playback/Chapters.h"
#include "Playback/IPlaybackEngine.h"

#include <QObject>
#include <QVariantList>

namespace tempest {

class PlaybackController;

/// The chapters of the current item: from the file itself, from its
/// description, or from what yt-dlp saved next to a download.
class ChapterController : public QObject {
    Q_OBJECT
    /// Objects with "text", "value" (the index) and "startMs".
    Q_PROPERTY(QVariantList chapters READ chapterList NOTIFY chaptersChanged)
    /// Start times in milliseconds, for marks on a seek bar.
    Q_PROPERTY(QVariantList starts READ starts NOTIFY chaptersChanged)
    /// -1 if there are none.
    Q_PROPERTY(int current READ current NOTIFY currentChanged)
    Q_PROPERTY(QString currentTitle READ currentTitle NOTIFY currentChanged)

public:
    /// Both must outlive the controller.
    ChapterController(IPlaybackEngine &engine, PlaybackController &player, QObject *parent = nullptr);

    QList<Chapter> chapters() const { return m_chapters; }
    QVariantList chapterList() const;
    QVariantList starts() const;
    int current() const { return m_current; }
    QString currentTitle() const;

    Q_INVOKABLE void play(int index);
    /// Returns the title of the chapter that plays then, or an empty text.
    Q_INVOKABLE QString next();
    /// Starts the current chapter over, or goes back if it only just began.
    Q_INVOKABLE QString previous();

signals:
    void chaptersChanged();
    void currentChanged();

private:
    void reload();
    void follow();

    IPlaybackEngine &m_engine;
    PlaybackController &m_player;
    QList<Chapter> m_chapters;
    int m_current = -1;
};

} // namespace tempest
