#pragma once

#include "Playback/IPlaybackEngine.h"

#include <QObject>
#include <QVariantList>

namespace tempest {

class PlaybackController;

/// Audio and subtitle tracks of the current video, and their timing.
class TrackController : public QObject {
    Q_OBJECT
    /// Choices as objects with a text and a value.
    Q_PROPERTY(QVariantList audioTracks READ audioTracks NOTIFY tracksChanged)
    /// Starts with "Off", which has the value 0.
    Q_PROPERTY(QVariantList subtitleTracks READ subtitleTracks NOTIFY tracksChanged)
    Q_PROPERTY(int audioTrack READ audioTrack WRITE setAudioTrack NOTIFY tracksChanged)
    Q_PROPERTY(int subtitleTrack READ subtitleTrack WRITE setSubtitleTrack NOTIFY tracksChanged)
    /// In milliseconds. Positive means later.
    Q_PROPERTY(int audioDelay READ audioDelay WRITE setAudioDelay NOTIFY delaysChanged)
    Q_PROPERTY(int subtitleDelay READ subtitleDelay WRITE setSubtitleDelay NOTIFY delaysChanged)

public:
    /// Both objects must outlive the controller.
    TrackController(IPlaybackEngine &engine, PlaybackController &player, QObject *parent = nullptr);

    QVariantList audioTracks() const { return choices(TrackKind::Audio); }
    QVariantList subtitleTracks() const;
    int audioTrack() const { return selected(TrackKind::Audio); }
    int subtitleTrack() const { return selected(TrackKind::Subtitle); }
    int audioDelay() const { return m_audioDelay; }
    int subtitleDelay() const { return m_subtitleDelay; }

    void setAudioTrack(int id);
    void setSubtitleTrack(int id);
    void setAudioDelay(int delayMs);
    void setSubtitleDelay(int delayMs);

    Q_INVOKABLE void addSubtitles(const QUrl &file);
    Q_INVOKABLE static bool isSubtitleFile(const QUrl &file);
    /// Switch to the track after the current one and return its name.
    Q_INVOKABLE QString nextAudioTrack() { return next(TrackKind::Audio); }
    Q_INVOKABLE QString nextSubtitleTrack() { return next(TrackKind::Subtitle); }

signals:
    void tracksChanged();
    void delaysChanged();
    void subtitlesRejected();
    /// The user chose subtitles: their title, or nothing for none.
    void subtitleChosen(const QString &title);
    /// The user chose a sound track in this language, a code such as "eng".
    void audioLanguageChosen(const QString &language);

private:
    QVariantList choices(TrackKind kind) const;
    int selected(TrackKind kind) const;
    QString next(TrackKind kind);

    IPlaybackEngine &m_engine;
    int m_audioDelay = 0;
    int m_subtitleDelay = 0;
};

/// For example "Japanese [FLAC 5.1]" or "English · Signs [ASS]".
QString trackName(const MediaTrack &track);

} // namespace tempest
