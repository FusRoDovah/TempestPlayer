#include "Controllers/TrackController.h"

#include "Controllers/PlaybackController.h"

#include <QFileInfo>
#include <QHash>
#include <QLocale>

#include <algorithm>

namespace tempest {
namespace {

constexpr int kLongestDelayMs = 60'000;

QString codecName(const QString &codec)
{
    static const QHash<QString, QString> names{
        {QStringLiteral("subrip"), QStringLiteral("SRT")},
        {QStringLiteral("hdmv_pgs_subtitle"), QStringLiteral("PGS")},
        {QStringLiteral("dvd_subtitle"), QStringLiteral("VobSub")},
        {QStringLiteral("mov_text"), QStringLiteral("TX3G")},
        {QStringLiteral("webvtt"), QStringLiteral("WebVTT")},
        {QStringLiteral("eac3"), QStringLiteral("E-AC-3")},
        {QStringLiteral("ac3"), QStringLiteral("AC-3")},
        {QStringLiteral("opus"), QStringLiteral("Opus")},
        {QStringLiteral("vorbis"), QStringLiteral("Vorbis")},
        {QStringLiteral("truehd"), QStringLiteral("TrueHD")},
    };
    if (codec.startsWith(u"pcm_"))
        return QStringLiteral("PCM");
    return names.value(codec, codec.toUpper());
}

} // namespace

QString trackName(const MediaTrack &track)
{
    QStringList names;
    if (!track.language.isEmpty() && track.language != u"und") {
        // "pt-BR" and the like: the first part is the language.
        const auto language = QLocale::codeToLanguage(track.language.section(u'-', 0, 0), QLocale::AnyLanguageCode);
        names << (language == QLocale::AnyLanguage ? track.language : QLocale::languageToString(language));
    }
    // Files next to the video are sometimes titled just "srt".
    if (!track.title.isEmpty() && !names.contains(track.title, Qt::CaseInsensitive)
        && track.title.compare(codecName(track.codec), Qt::CaseInsensitive) != 0)
        names << track.title;
    if (names.isEmpty())
        names << TrackController::tr("Track %1").arg(track.id);

    QString format = codecName(track.codec);
    if (track.channels == 6 || track.channels == 8)
        format += track.channels == 6 ? QLatin1String(" 5.1") : QLatin1String(" 7.1");
    return names.join(QStringLiteral(" · ")) + (format.isEmpty() ? QString() : QStringLiteral(" [%1]").arg(format));
}

TrackController::TrackController(IPlaybackEngine &engine, PlaybackController &player, QObject *parent)
    : QObject(parent), m_engine(engine)
{
    connect(&engine, &IPlaybackEngine::tracksChanged, this, &TrackController::tracksChanged);
    connect(&engine, &IPlaybackEngine::subtitlesRejected, this, &TrackController::subtitlesRejected);
    // A correction fits one file only.
    connect(&player, &PlaybackController::mediaChanged, this, [this] {
        setAudioDelay(0);
        setSubtitleDelay(0);
    });
}

QVariantList TrackController::choices(TrackKind kind) const
{
    QVariantList choices;
    const QList<MediaTrack> tracks = m_engine.tracks();
    for (const MediaTrack &track : tracks) {
        if (track.kind == kind)
            choices << QVariantMap{{QStringLiteral("text"), trackName(track)}, {QStringLiteral("value"), track.id}};
    }
    return choices;
}

QVariantList TrackController::subtitleTracks() const
{
    return QVariantList{QVariantMap{{QStringLiteral("text"), tr("Off")}, {QStringLiteral("value"), 0}}}
        + choices(TrackKind::Subtitle);
}

int TrackController::selected(TrackKind kind) const
{
    const QList<MediaTrack> tracks = m_engine.tracks();
    for (const MediaTrack &track : tracks) {
        if (track.kind == kind && track.selected)
            return track.id;
    }
    return 0;
}

void TrackController::setAudioTrack(int id)
{
    m_engine.selectTrack(TrackKind::Audio, id);
    const QList<MediaTrack> tracks = m_engine.tracks();
    const auto chosen = std::ranges::find_if(tracks, [id](const MediaTrack &track) { return track.kind == TrackKind::Audio && track.id == id; });
    if (chosen != tracks.cend() && !chosen->language.isEmpty() && chosen->language != u"und")
        emit audioLanguageChosen(chosen->language);
}

void TrackController::setSubtitleTrack(int id)
{
    m_engine.selectTrack(TrackKind::Subtitle, id);
    const QList<MediaTrack> tracks = m_engine.tracks();
    const auto chosen = std::ranges::find_if(tracks, [id](const MediaTrack &track) { return track.kind == TrackKind::Subtitle && track.id == id; });
    emit subtitleChosen(chosen == tracks.cend() ? QString() : chosen->title);
}

QString TrackController::next(TrackKind kind)
{
    const QVariantList options = kind == TrackKind::Audio ? audioTracks() : subtitleTracks();
    if (options.isEmpty())
        return {};
    const auto valueOf = [](const QVariant &option) { return option.toMap().value(QStringLiteral("value")).toInt(); };
    const auto current = std::ranges::find(options, selected(kind), valueOf);
    const QVariant following =
        current == options.cend() ? options.constFirst() : options.at((current - options.cbegin() + 1) % options.size());
    if (kind == TrackKind::Subtitle)
        setSubtitleTrack(valueOf(following));
    else
        setAudioTrack(valueOf(following));
    return following.toMap().value(QStringLiteral("text")).toString();
}

void TrackController::setAudioDelay(int delayMs)
{
    delayMs = std::clamp(delayMs, -kLongestDelayMs, kLongestDelayMs);
    if (delayMs == m_audioDelay)
        return;
    m_audioDelay = delayMs;
    m_engine.setDelay(TrackKind::Audio, delayMs);
    emit delaysChanged();
}

void TrackController::setSubtitleDelay(int delayMs)
{
    delayMs = std::clamp(delayMs, -kLongestDelayMs, kLongestDelayMs);
    if (delayMs == m_subtitleDelay)
        return;
    m_subtitleDelay = delayMs;
    m_engine.setDelay(TrackKind::Subtitle, delayMs);
    emit delaysChanged();
}

void TrackController::addSubtitles(const QUrl &file)
{
    m_engine.addSubtitles(file);
}

bool TrackController::isSubtitleFile(const QUrl &file)
{
    static const QStringList suffixes{QStringLiteral("srt"), QStringLiteral("ass"), QStringLiteral("ssa"),
                                      QStringLiteral("vtt"), QStringLiteral("sub"), QStringLiteral("sup")};
    return suffixes.contains(QFileInfo(file.path()).suffix(), Qt::CaseInsensitive);
}

} // namespace tempest
