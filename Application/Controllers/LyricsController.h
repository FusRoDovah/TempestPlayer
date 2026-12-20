#pragma once

#include "Lyrics/ILyricsFinder.h"
#include "Lyrics/Lyrics.h"
#include "Settings/ISettingsStore.h"

#include <QObject>
#include <QUrl>
#include <QVariantList>

#include <functional>

namespace tempest {

class PlaybackController;

/// The lyrics of the current song: from an .lrc file next to it, from its
/// tags, or from the internet if the user wants that.
class LyricsController : public QObject {
    Q_OBJECT
    /// Objects with "text", "reading" (in Latin letters, may be empty) and "startMs".
    Q_PROPERTY(QVariantList lines READ lineList NOTIFY linesChanged)
    /// Whether the lines have times.
    Q_PROPERTY(bool timed READ isTimed NOTIFY linesChanged)
    Q_PROPERTY(bool hasReadings READ hasReadings NOTIFY linesChanged)
    /// "ja", "ko", "zh" or empty; the same character looks different in each.
    Q_PROPERTY(QString language READ language NOTIFY linesChanged)
    /// They came from the internet.
    Q_PROPERTY(bool found READ isFound NOTIFY linesChanged)
    /// The line that is sung, or -1.
    Q_PROPERTY(int current READ current NOTIFY currentChanged)
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    /// Set while somebody looks at the lyrics. Nothing is loaded otherwise.
    Q_PROPERTY(bool watching READ isWatching WRITE setWatching NOTIFY watchingChanged)
    Q_PROPERTY(bool online READ isOnline WRITE setOnline NOTIFY settingsChanged)
    Q_PROPERTY(bool showReadings READ showsReadings WRITE setShowReadings NOTIFY settingsChanged)

public:
    enum State { Idle, Loading, Ready, Missing, Failed };
    Q_ENUM(State)
    /// Reads the lyrics inside a music file. Called from another thread.
    using ReadTags = std::function<QString(const QString &path)>;

    /// All must outlive the controller.
    LyricsController(PlaybackController &player, ISettingsStore &settings, ReadTags readTags, ILyricsFinder &finder,
                     QObject *parent = nullptr);

    QVariantList lineList() const { return m_list; }
    bool isTimed() const { return !m_lines.isEmpty() && m_lines.constFirst().startMs >= 0; }
    bool hasReadings() const { return m_hasReadings; }
    QString language() const { return m_language; }
    bool isFound() const { return m_isFound; }
    int current() const { return m_current; }
    State state() const { return m_state; }
    bool isWatching() const { return m_watching; }
    bool isOnline() const { return m_online; }
    bool showsReadings() const { return m_showReadings; }

    void setWatching(bool watching);
    void setOnline(bool online);
    void setShowReadings(bool show);

    /// Plays from this line.
    Q_INVOKABLE void play(int index);
    Q_INVOKABLE void retry();

signals:
    void linesChanged();
    void currentChanged();
    void stateChanged();
    void watchingChanged();
    void settingsChanged();

private:
    void reset();
    void load();
    void search();
    void show(const QString &text, bool found);
    void setLines(const QList<LyricLine> &lines, bool found);
    void setState(State state);
    void follow();

    PlaybackController &m_player;
    ISettingsStore &m_settings;
    const ReadTags m_readTags;
    ILyricsFinder &m_finder;
    QList<LyricLine> m_lines;
    QVariantList m_list;
    QString m_language;
    bool m_hasReadings = false;
    bool m_isFound = false;
    int m_current = -1;
    State m_state = Idle;
    bool m_watching = false;
    bool m_online = false;
    bool m_showReadings = true;
    bool m_waitsForDuration = false;
    int m_request = 0; ///< Tells late answers from current ones.
};

} // namespace tempest
