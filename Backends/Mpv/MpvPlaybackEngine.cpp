#include "MpvPlaybackEngine.h"

#include "EqualizerChain.h"

#include <QDir>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QVarLengthArray>

#include <algorithm>
#include <cstring>
#include <optional>
#include <utility>

namespace tempest {
namespace {

Q_LOGGING_CATEGORY(lcEngine, "tempest.mpv.engine")

enum Property : quint64 { TimePos = 1, Duration, Pause, PausedForCache, VideoTrack, AudioDevices, TrackList, Title, RadioTitle, ChapterList, PictureParams };

// Tells replies about the next item from those about the current one.
constexpr quint64 kNextReply = quint64(1) << 63;
constexpr quint64 kSubtitleReply = quint64(1) << 62;
constexpr quint64 kScreenshotReply = quint64(1) << 61;

QByteArray mpvTarget(const QUrl &source)
{
    return source.isLocalFile() ? QDir::toNativeSeparators(source.toLocalFile()).toUtf8() : source.toEncoded();
}

bool isWebAddress(const QUrl &source)
{
    static const QStringList schemes{QStringLiteral("https"), QStringLiteral("http"), QStringLiteral("rtsps"),
                                     QStringLiteral("rtsp")};
    return schemes.contains(source.scheme());
}

/// The value of a key in mpv's data, or null.
const mpv_node *valueIn(const mpv_node &map, const char *key)
{
    for (int i = 0; i < map.u.list->num; ++i) {
        if (std::strcmp(map.u.list->keys[i], key) == 0)
            return &map.u.list->values[i];
    }
    return nullptr;
}

QString textIn(const mpv_node &map, const char *key)
{
    const mpv_node *value = valueIn(map, key);
    return value && value->format == MPV_FORMAT_STRING ? QString::fromUtf8(value->u.string) : QString();
}

int numberIn(const mpv_node &map, const char *key)
{
    const mpv_node *value = valueIn(map, key);
    return value && value->format == MPV_FORMAT_INT64 ? static_cast<int>(value->u.int64) : 0;
}

bool flagIn(const mpv_node &map, const char *key)
{
    const mpv_node *value = valueIn(map, key);
    return value && value->format == MPV_FORMAT_FLAG && value->u.flag;
}

template <typename Visit>
void forEachMap(const mpv_node &list, Visit visit)
{
    if (list.format != MPV_FORMAT_NODE_ARRAY)
        return;
    for (int i = 0; i < list.u.list->num; ++i) {
        if (list.u.list->values[i].format == MPV_FORMAT_NODE_MAP)
            visit(list.u.list->values[i]);
    }
}

QList<MediaTrack> readTracks(const mpv_node &list)
{
    QList<MediaTrack> tracks;
    forEachMap(list, [&](const mpv_node &entry) {
        const QString type = textIn(entry, "type");
        if (type != u"audio" && type != u"sub")
            return;
        tracks.append({
            .kind = type == u"audio" ? TrackKind::Audio : TrackKind::Subtitle,
            .id = numberIn(entry, "id"),
            .title = textIn(entry, "title"),
            .language = textIn(entry, "lang"),
            .codec = textIn(entry, "codec"),
            .channels = numberIn(entry, "demux-channel-count"),
            .selected = flagIn(entry, "selected"),
        });
    });
    return tracks;
}

PlaybackErrorKind errorKind(int mpvError, bool isLocal)
{
    switch (mpvError) {
    case MPV_ERROR_UNKNOWN_FORMAT:
    case MPV_ERROR_NOTHING_TO_PLAY:
        return PlaybackErrorKind::UnsupportedFormat;
    case MPV_ERROR_LOADING_FAILED:
        return isLocal ? PlaybackErrorKind::UnsupportedFormat : PlaybackErrorKind::Network;
    default:
        return PlaybackErrorKind::Internal;
    }
}

} // namespace

MpvPlaybackEngine::MpvPlaybackEngine(MpvHandle mpv, QObject *parent)
    : IPlaybackEngine(parent), m_mpv(std::move(mpv))
{
    Q_ASSERT(m_mpv);
    mpv_observe_property(m_mpv.get(), TimePos, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv.get(), Duration, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv.get(), Pause, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv.get(), PausedForCache, "paused-for-cache", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv.get(), VideoTrack, "current-tracks/video/id", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv.get(), AudioDevices, "audio-device-list", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv.get(), TrackList, "track-list", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv.get(), ChapterList, "chapter-list", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv.get(), PictureParams, "video-dec-params", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv.get(), Title, "metadata/by-key/title", MPV_FORMAT_STRING);
    mpv_observe_property(m_mpv.get(), RadioTitle, "metadata/by-key/icy-title", MPV_FORMAT_STRING);
    mpv_request_log_messages(m_mpv.get(), "warn");
    mpv_set_wakeup_callback(
        m_mpv.get(),
        [](void *self) {
            QMetaObject::invokeMethod(static_cast<MpvPlaybackEngine *>(self),
                                      &MpvPlaybackEngine::processEvents, Qt::QueuedConnection);
        },
        this);
}

MpvPlaybackEngine::~MpvPlaybackEngine()
{
    // The video renderer may keep mpv alive a little longer than this object.
    mpv_set_wakeup_callback(m_mpv.get(), nullptr, nullptr);
    command({"stop"});
}

void MpvPlaybackEngine::load(const QUrl &source, const LoadOptions &options)
{
    unload(PlaybackState::Loading);

    if (!source.isLocalFile() && !isWebAddress(source)) {
        command({"stop"});
        QMetaObject::invokeMethod(this, [this, id = m_loadId] {
            if (id == m_loadId)
                fail(PlaybackErrorKind::UnsupportedFormat, QStringLiteral("Unsupported address"));
        }, Qt::QueuedConnection);
        return;
    }
    if (source.isLocalFile()) {
        const QFileInfo file(source.toLocalFile());
        if (!file.isFile() || !file.isReadable()) {
            const auto kind = file.exists() ? PlaybackErrorKind::AccessDenied : PlaybackErrorKind::NotFound;
            command({"stop"});
            QMetaObject::invokeMethod(this, [this, id = m_loadId, kind] {
                if (id == m_loadId)
                    fail(kind, QStringLiteral("The file cannot be opened"));
            }, Qt::QueuedConnection);
            return;
        }
    }

    m_isLocal = source.isLocalFile();
    m_isPrepared = source == m_prepared.source;
    setHeaders(m_isPrepared ? m_prepared.headers : QMap<QString, QString>());
    m_httpError.clear();
    m_logged.clear();
    m_paused = options.startPaused;
    setFlag("pause", m_paused);
    const QByteArray start = "start=" + QByteArray::number(std::max<qint64>(0, options.startMs) / 1000.0, 'f', 3);
    // mpv 0.38 (client API 2.3) added the place in the playlist.
    if (mpv_client_api_version() >= MPV_MAKE_VERSION(2, 3))
        command({"loadfile", mpvTarget(source), "replace", "-1", start}, m_loadId);
    else
        command({"loadfile", mpvTarget(source), "replace", start}, m_loadId);
    storeEqualizer();
}

void MpvPlaybackEngine::setNext(const std::optional<QUrl> &source)
{
    if (m_expectedEntry < 0 && m_state != PlaybackState::Loading)
        return;
    ++m_nextId;
    m_nextEntry = -1;
    command({"playlist-clear"}); // Keeps the current item.
    if (!source || (source->isLocalFile() ? !QFileInfo(source->toLocalFile()).isFile() : !isWebAddress(*source)))
        return;
    command({"loadfile", mpvTarget(*source), "append"}, kNextReply | m_nextId);
}

void MpvPlaybackEngine::play()
{
    if (m_loaded)
        setFlag("pause", false);
}

void MpvPlaybackEngine::pause()
{
    if (m_loaded)
        setFlag("pause", true);
}

void MpvPlaybackEngine::stop()
{
    unload(PlaybackState::Stopped);
    command({"stop"});
}

void MpvPlaybackEngine::seek(qint64 positionMs)
{
    if (!m_loaded)
        return;
    positionMs = std::max<qint64>(0, positionMs);
    if (m_durationMs >= 0)
        positionMs = std::min(positionMs, m_durationMs);
    m_seeking = true;
    storeEqualizer();
    command({"seek", QByteArray::number(positionMs / 1000.0, 'f', 3), "absolute+exact"});
    setPosition(positionMs);
}

void MpvPlaybackEngine::setVolume(double volume)
{
    m_volume = std::clamp(volume, 0.0, 1.0);
    double percent = m_volume * 100;
    mpv_set_property_async(m_mpv.get(), 0, "volume", MPV_FORMAT_DOUBLE, &percent);
}

void MpvPlaybackEngine::setSpeed(double speed)
{
    m_speed = std::clamp(speed, 0.25, 4.0);
    mpv_set_property_async(m_mpv.get(), 0, "speed", MPV_FORMAT_DOUBLE, &m_speed);
}

void MpvPlaybackEngine::selectTrack(TrackKind kind, int id)
{
    if (m_loaded)
        setText(kind == TrackKind::Audio ? "aid" : "sid", id > 0 ? QByteArray::number(id) : QByteArrayLiteral("no"));
}

void MpvPlaybackEngine::setSubtitleStyle(const SubtitleStyle &style)
{
    const auto number = [](double value) { return QByteArray::number(value, 'f', 2); };
    const auto color = [](const QString &rgb, double opacity) { // As #AARRGGBB
        const int alpha = qRound(std::clamp(opacity, 0.0, 1.0) * 255);
        return '#' + QByteArray::number(alpha, 16).rightJustified(2, '0') + rgb.mid(1).toLatin1();
    };
    const bool boxed = style.backgroundOpacity > 0;
    const QByteArray background = color(style.backgroundColor, style.backgroundOpacity);
    const QByteArray shadow = color(QStringLiteral("#000000"), style.opacity * 0.75);

    // Newer versions have smaller text and thinner lines, one colour for box and
    // shadow, and an option that says which. Older ones draw a box whenever
    // its colour can be seen.
    char *kind = mpv_get_property_string(m_mpv.get(), "sub-border-style");
    const double normalSize = kind ? 38 : 55;
    const double thickness = kind ? 0.55 : 1;

    setText("sub-font", style.font.isEmpty() ? QByteArrayLiteral("sans-serif") : style.font.toUtf8());
    setText("sub-font-size", number(normalSize * style.size));
    setText("sub-bold", style.bold ? "yes" : "no");
    setText("sub-color", color(style.color, style.opacity));
    setText("sub-border-color", color(style.outlineColor, style.opacity));
    setText("sub-border-size", number(thickness * style.outline));
    setText("sub-shadow-offset", number(thickness * (boxed ? 6 : style.shadow))); // Around the text in a box.
    if (kind) {
        setText("sub-border-style", boxed ? "background-box" : "outline-and-shadow");
        setText("sub-back-color", boxed ? background : shadow);
    } else {
        setText("sub-shadow-color", shadow);
        setText("sub-back-color", boxed ? background : QByteArrayLiteral("#00000000"));
    }
    mpv_free(kind);
    setText("sub-pos", number(100 * (1 - std::clamp(style.raised, 0.0, 1.0))));
    setText("sub-ass-override", style.always ? "force" : "yes");
}

void MpvPlaybackEngine::addSubtitles(const QUrl &file)
{
    if (m_loaded && file.isLocalFile())
        command({"sub-add", mpvTarget(file), "select"}, kSubtitleReply | m_loadId);
}

void MpvPlaybackEngine::setDelay(TrackKind kind, qint64 delayMs)
{
    double seconds = double(delayMs) / 1000;
    mpv_set_property_async(m_mpv.get(), 0, kind == TrackKind::Audio ? "audio-delay" : "sub-delay", MPV_FORMAT_DOUBLE,
                           &seconds);
}

void MpvPlaybackEngine::stepFrame(bool forward)
{
    if (m_loaded && m_hasVideo)
        command({forward ? "frame-step" : "frame-back-step"});
}

void MpvPlaybackEngine::setPictureShape(const PictureShape &shape)
{
    if (shape == m_shape)
        return;
    m_shape = shape;
    setText("video-aspect-override", shape.aspect > 0 ? QByteArray::number(shape.aspect, 'f', 5) : QByteArrayLiteral("no"));
    setText("panscan", shape.fill ? "1" : "0");
    cropPicture();
}

void MpvPlaybackEngine::readPictureSize(const mpv_node &params)
{
    if (params.format != MPV_FORMAT_NODE_MAP)
        return;
    const mpv_node *aspect = valueIn(params, "aspect");
    const PictureSize size{numberIn(params, "w"), numberIn(params, "h"),
                           aspect && aspect->format == MPV_FORMAT_DOUBLE ? aspect->u.double_ : 0, numberIn(params, "rotate") % 180 == 90};
    if (size == m_pictureSize)
        return;
    m_pictureSize = size;
    cropPicture();
}

void MpvPlaybackEngine::cropPicture()
{
    const double aspect = m_shape.aspect > 0 ? m_shape.aspect : m_pictureSize.aspect;
    QByteArray area;
    if (m_shape.crop > 0 && aspect > 0 && m_pictureSize.width > 0 && m_pictureSize.height > 0) {
        const double wanted = m_pictureSize.isTurned ? 1 / m_shape.crop : m_shape.crop;
        // mpv takes the middle.
        const int width = qRound(m_pictureSize.width * std::min(1.0, wanted / aspect));
        const int height = qRound(m_pictureSize.height * std::min(1.0, aspect / wanted));
        if (width > 0 && height > 0)
            area = QByteArray::number(width) + 'x' + QByteArray::number(height);
    }
    setText("video-crop", area);
}

void MpvPlaybackEngine::takeScreenshot(const QString &path, bool withSubtitles)
{
    if (!m_loaded || !m_hasVideo) {
        emit screenshotTaken(path, false);
        return;
    }
    const quint64 id = kScreenshotReply | ++m_screenshotId;
    m_screenshots.insert(id, path);
    command({"screenshot-to-file", QDir::toNativeSeparators(path).toUtf8(), withSubtitles ? "subtitles" : "video"}, id);
}

void MpvPlaybackEngine::setLoudnessMode(LoudnessMode mode)
{
    setText("replaygain", mode == LoudnessMode::Track ? "track" : mode == LoudnessMode::Album ? "album" : "no");
}

void MpvPlaybackEngine::setEqualizer(const EqualizerGains &gains)
{
    if (gains == m_equalizer)
        return;
    m_equalizer = gains;
    m_equalizerStored = false;
    if (!m_loaded)
        return storeEqualizer();
    if (!m_hasEqualizer) {
        // Adding it with all bands at zero is inaudible.
        setText("af", equalizerFilter({}));
        m_hasEqualizer = true;
    }
    adjustEqualizer();
}

void MpvPlaybackEngine::adjustEqualizer()
{
    for (const QList<QByteArray> &change : equalizerCommands(m_equalizer))
        command(change);
}

void MpvPlaybackEngine::storeEqualizer()
{
    if (m_equalizerStored)
        return;
    m_equalizerStored = true;
    m_hasEqualizer = m_equalizer != EqualizerGains{};
    setText("af", m_hasEqualizer ? equalizerFilter(m_equalizer) : QByteArray());
}

void MpvPlaybackEngine::setAudioDevice(const QString &id)
{
    setText("audio-device", id.isEmpty() ? QByteArrayLiteral("auto") : id.toUtf8());
}

void MpvPlaybackEngine::readAudioDevices(const mpv_node &list)
{
    QList<AudioDevice> devices;
    forEachMap(list, [&](const mpv_node &entry) {
        const AudioDevice device{textIn(entry, "name"), textIn(entry, "description")};
        // Leaves out "auto" and outputs of drivers that are not in use.
        if (device.id.startsWith(u"wasapi/"))
            devices.append(device);
    });
    if (devices == m_audioDevices)
        return;
    m_audioDevices = devices;
    emit audioDevicesChanged();
}

void MpvPlaybackEngine::processEvents()
{
    // mpv hands over waiting events before waiting log messages, but those
    // say what went wrong. So failures are handled last.
    std::optional<mpv_event_end_file> failure;
    for (;;) {
        const mpv_event *event = mpv_wait_event(m_mpv.get(), 0);
        switch (event->event_id) {
        case MPV_EVENT_NONE:
            if (failure)
                handleEndOfFile(*failure);
            return;
        case MPV_EVENT_PROPERTY_CHANGE:
        case MPV_EVENT_GET_PROPERTY_REPLY:
            handlePropertyChange(*event);
            break;
        case MPV_EVENT_COMMAND_REPLY:
            handleLoadReply(*event);
            break;
        case MPV_EVENT_START_FILE:
            m_startedEntry = static_cast<mpv_event_start_file *>(event->data)->playlist_entry_id;
            break;
        case MPV_EVENT_FILE_LOADED:
            handleFileLoaded();
            break;
        case MPV_EVENT_PLAYBACK_RESTART:
            m_seeking = false;
            break;
        case MPV_EVENT_END_FILE: {
            const auto &end = *static_cast<mpv_event_end_file *>(event->data);
            if (end.reason == MPV_END_FILE_REASON_ERROR)
                failure = end;
            else
                handleEndOfFile(end);
            break;
        }
        case MPV_EVENT_LOG_MESSAGE:
            handleLogMessage(*static_cast<mpv_event_log_message *>(event->data));
            break;
        default:
            break;
        }
    }
}

void MpvPlaybackEngine::handleLogMessage(const mpv_event_log_message &message)
{
    QString text = QString::fromUtf8(message.text).trimmed();
    static const QRegularExpression httpError(QStringLiteral("HTTP error \\d{3}[\\w -]*"));
    if (const QRegularExpressionMatch match = httpError.match(text); match.hasMatch())
        m_httpError = match.captured().trimmed();
    // Some streams cause the same warning for every frame.
    static const QRegularExpression numbers(QStringLiteral("\\d+"));
    if (++m_logged[QString(text).remove(numbers)] > 5)
        return;
    qCWarning(lcEngine).noquote() << message.prefix << withoutSecrets(text);
}

QString MpvPlaybackEngine::withoutSecrets(QString text)
{
    if (!text.contains(u"://"))
        return text;
    static const QRegularExpression address(
        QStringLiteral("(\\b[a-zA-Z][\\w+.-]*://)(?:[^/\\s'\"@]+@)?([^/\\s'\"?#:]+)[^\\s'\"]*"));
    QString result;
    qsizetype from = 0;
    for (QRegularExpressionMatchIterator it = address.globalMatch(text); it.hasNext();) {
        const QRegularExpressionMatch match = it.next();
        result += QStringView(text).mid(from, match.capturedStart() - from);
        result += match.captured(1) + match.captured(2);
        if (match.capturedEnd() > match.capturedEnd(2))
            result += QStringLiteral("/...");
        from = match.capturedEnd();
    }
    result += QStringView(text).mid(from);
    return result;
}

StreamStats MpvPlaybackEngine::streamStats() const
{
    if (!m_loaded && m_state != PlaybackState::Loading)
        return {};
    const auto number = [this](const char *name) {
        double value = 0;
        mpv_get_property(m_mpv.get(), name, MPV_FORMAT_DOUBLE, &value);
        return value;
    };
    const auto text = [this](const char *name) {
        char *value = mpv_get_property_string(m_mpv.get(), name);
        const QString result = QString::fromUtf8(value);
        mpv_free(value);
        return result;
    };
    return {
        .videoCodec = text("current-tracks/video/codec"),
        .width = static_cast<int>(number("video-params/dw")),
        .height = static_cast<int>(number("video-params/dh")),
        .framesPerSecond = number("container-fps"),
        .audioCodec = text("current-tracks/audio/codec"),
        .videoBitsPerSecond = number("video-bitrate"),
        .audioBitsPerSecond = number("audio-bitrate"),
        .downloadBytesPerSecond = qRound64(number("cache-speed")),
        .bufferPercent = static_cast<int>(number("cache-buffering-state")),
        .bufferedMs = qRound64(number("demuxer-cache-duration") * 1000),
    };
}

void MpvPlaybackEngine::handleFileLoaded()
{
    if (m_startedEntry != m_expectedEntry)
        return;
    m_loaded = true;
    if (!m_equalizerStored)
        adjustEqualizer();
    updateLoadedState();
    if (m_isPrepared) {
        // Some streams are only a picture, with the sound at another address.
        int64_t audio = 0;
        bool isSilent = mpv_get_property(m_mpv.get(), "current-tracks/audio/id", MPV_FORMAT_INT64, &audio) < 0;
        for (const StreamRequest::Track &track : m_prepared.audio) {
            command({"audio-add", mpvTarget(track.source), isSilent ? "select" : "auto", track.label.toUtf8()});
            isSilent = false;
        }
        for (qsizetype i = 0; i < m_prepared.subtitles.size(); ++i) {
            const StreamRequest::Track &track = m_prepared.subtitles.at(i);
            // mpv reads "memory://" as the data itself.
            const QByteArray target = track.text.isEmpty() ? mpvTarget(track.source) : "memory://" + track.text.toUtf8();
            command({"sub-add", target, i == m_prepared.subtitle ? "select" : "auto", track.label.toUtf8()});
        }
    }
    // mpv reports no change if two items in a row have the same value.
    requestProperty(Duration, "duration", MPV_FORMAT_DOUBLE);
    requestProperty(VideoTrack, "current-tracks/video/id", MPV_FORMAT_INT64);
    requestProperty(TrackList, "track-list", MPV_FORMAT_NODE);
    requestProperty(ChapterList, "chapter-list", MPV_FORMAT_NODE);
    if (!m_isLocal) {
        requestProperty(Title, "metadata/by-key/title", MPV_FORMAT_STRING);
        requestProperty(RadioTitle, "metadata/by-key/icy-title", MPV_FORMAT_STRING);
    }
}

void MpvPlaybackEngine::handlePropertyChange(const mpv_event &event)
{
    const auto &property = *static_cast<mpv_event_property *>(event.data);
    const bool hasValue = event.error >= 0 && property.format != MPV_FORMAT_NONE;

    switch (event.reply_userdata) {
    case TimePos:
        // Positions from before a seek would make the seek bar jump back.
        if (hasValue && m_startedEntry == m_expectedEntry && !m_seeking)
            setPosition(std::max<qint64>(0, qRound64(*static_cast<double *>(property.data) * 1000)));
        break;
    case Duration:
        if (hasValue && m_startedEntry == m_expectedEntry)
            setDuration(qRound64(*static_cast<double *>(property.data) * 1000));
        break;
    case Pause:
        if (hasValue)
            m_paused = *static_cast<int *>(property.data);
        updateLoadedState();
        break;
    case PausedForCache:
        m_buffering = hasValue && *static_cast<int *>(property.data);
        updateLoadedState();
        break;
    case VideoTrack:
        setHasVideo(hasValue && m_startedEntry == m_expectedEntry);
        break;
    case TrackList:
        if (hasValue && m_startedEntry == m_expectedEntry)
            setTracks(readTracks(*static_cast<mpv_node *>(property.data)));
        break;
    case Title:
    case RadioTitle:
        if (hasValue && !m_isLocal && !(m_isPrepared && !m_prepared.title.isEmpty()) && m_startedEntry == m_expectedEntry)
            emit titleChanged(QString::fromUtf8(*static_cast<char **>(property.data)).trimmed());
        break;
    case ChapterList:
        if (m_startedEntry == m_expectedEntry && m_loaded)
            readChapters(hasValue ? *static_cast<mpv_node *>(property.data) : mpv_node{});
        break;
    case PictureParams:
        if (hasValue)
            readPictureSize(*static_cast<mpv_node *>(property.data));
        break;
    case AudioDevices:
        if (hasValue)
            readAudioDevices(*static_cast<mpv_node *>(property.data));
        break;
    default:
        break;
    }
}

void MpvPlaybackEngine::handleLoadReply(const mpv_event &event)
{
    if (event.reply_userdata == (kSubtitleReply | m_loadId)) {
        if (event.error < 0)
            emit subtitlesRejected();
        return;
    }
    if (const auto screenshot = m_screenshots.constFind(event.reply_userdata); screenshot != m_screenshots.cend()) {
        const QString path = *screenshot;
        m_screenshots.erase(screenshot);
        if (event.error < 0)
            qCWarning(lcEngine, "Screenshot: %s", mpv_error_string(event.error));
        emit screenshotTaken(path, event.error >= 0);
        return;
    }
    const bool isNext = event.reply_userdata == (kNextReply | m_nextId);
    if (!isNext && (event.reply_userdata != m_loadId || m_state != PlaybackState::Loading))
        return;
    if (event.error < 0) {
        if (isNext)
            return; // The current item then simply ends.
        fail(PlaybackErrorKind::Internal, QString::fromUtf8(mpv_error_string(event.error)));
        return;
    }
    const mpv_node &result = static_cast<mpv_event_command *>(event.data)->result;
    if (result.format != MPV_FORMAT_NODE_MAP)
        return;
    for (int i = 0; i < result.u.list->num; ++i) {
        if (std::strcmp(result.u.list->keys[i], "playlist_entry_id") == 0)
            (isNext ? m_nextEntry : m_expectedEntry) = result.u.list->values[i].u.int64;
    }
}

void MpvPlaybackEngine::handleEndOfFile(const mpv_event_end_file &end)
{
    if (m_expectedEntry < 0 || end.playlist_entry_id != m_expectedEntry)
        return;
    if (end.reason == MPV_END_FILE_REASON_EOF) {
        if (m_nextEntry >= 0) {
            advance();
            return;
        }
        // mpv may just have begun an item that was replaced at this moment.
        command({"stop"});
        unload(PlaybackState::Stopped);
        emit finished();
    } else if (end.reason == MPV_END_FILE_REASON_ERROR) {
        command({"stop"}); // Otherwise mpv goes on with the next item.
        if (m_httpError.isEmpty())
            fail(errorKind(end.error, m_isLocal), QString::fromUtf8(mpv_error_string(end.error)));
        else
            fail(PlaybackErrorKind::Network, m_httpError);
    }
}

/// Follows mpv to the next item, which it has begun by itself.
void MpvPlaybackEngine::advance()
{
    ++m_loadId;
    m_expectedEntry = std::exchange(m_nextEntry, -1);
    m_loaded = false;
    m_seeking = false;
    setPosition(0);
    setDuration(-1);
    setChapters({});
    emit advanced();
}

void MpvPlaybackEngine::fail(PlaybackErrorKind kind, const QString &message)
{
    unload(PlaybackState::Failed);
    emit errorOccurred({kind, message});
}

/// Forgets the current file and ignores whatever mpv still reports about it.
void MpvPlaybackEngine::unload(PlaybackState state)
{
    ++m_loadId;
    m_expectedEntry = -1;
    m_startedEntry = -2; // Never equal to m_expectedEntry.
    ++m_nextId;
    m_nextEntry = -1;
    m_loaded = false;
    m_buffering = false;
    m_seeking = false;
    setPosition(0);
    setDuration(-1);
    setHasVideo(false);
    setTracks({});
    setChapters({});
    setState(state);
}

void MpvPlaybackEngine::updateLoadedState()
{
    if (!m_loaded)
        return;
    setState(m_paused      ? PlaybackState::Paused
             : m_buffering ? PlaybackState::Buffering
                           : PlaybackState::Playing);
}

void MpvPlaybackEngine::command(const QList<QByteArray> &arguments, quint64 replyId)
{
    QVarLengthArray<const char *, 8> raw;
    for (const QByteArray &argument : arguments)
        raw.append(argument.constData());
    raw.append(nullptr);
    if (const int error = mpv_command_async(m_mpv.get(), replyId, raw.data()); error < 0)
        qCWarning(lcEngine, "%s: %s", raw[0], mpv_error_string(error));
}

void MpvPlaybackEngine::requestProperty(quint64 id, const char *name, mpv_format format)
{
    mpv_get_property_async(m_mpv.get(), id, name, format);
}

void MpvPlaybackEngine::setFlag(const char *property, bool value)
{
    int flag = value;
    mpv_set_property_async(m_mpv.get(), 0, property, MPV_FORMAT_FLAG, &flag);
}

void MpvPlaybackEngine::setHeaders(const QMap<QString, QString> &headers)
{
    QList<QByteArray> lines;
    for (auto header = headers.begin(); header != headers.end(); ++header) {
        // A line break would start a header of its own.
        if (!(header.key() + header.value()).contains(QRegularExpression(QStringLiteral("[\\r\\n]"))))
            lines.append((header.key() + QStringLiteral(": ") + header.value()).toUtf8());
    }
    QList<mpv_node> values;
    for (QByteArray &line : lines) {
        mpv_node value{};
        value.format = MPV_FORMAT_STRING;
        value.u.string = line.data();
        values.append(value);
    }
    mpv_node_list list{.num = static_cast<int>(values.size()), .values = values.data(), .keys = nullptr};
    mpv_node node{};
    node.format = MPV_FORMAT_NODE_ARRAY;
    node.u.list = &list;
    mpv_set_property_async(m_mpv.get(), 0, "http-header-fields", MPV_FORMAT_NODE, &node);
}

void MpvPlaybackEngine::setText(const char *property, const QByteArray &value)
{
    const char *text = value.constData();
    mpv_set_property_async(m_mpv.get(), 0, property, MPV_FORMAT_STRING, &text);
}

void MpvPlaybackEngine::setState(PlaybackState state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged(state);
}

void MpvPlaybackEngine::setPosition(qint64 positionMs)
{
    if (m_positionMs == positionMs)
        return;
    m_positionMs = positionMs;
    emit positionChanged(positionMs);
}

void MpvPlaybackEngine::setDuration(qint64 durationMs)
{
    if (m_durationMs == durationMs)
        return;
    m_durationMs = durationMs;
    emit durationChanged(durationMs);
}

void MpvPlaybackEngine::setTracks(const QList<MediaTrack> &tracks)
{
    if (m_tracks == tracks)
        return;
    m_tracks = tracks;
    emit tracksChanged();
}

void MpvPlaybackEngine::readChapters(const mpv_node &list)
{
    QList<Chapter> chapters;
    forEachMap(list, [&](const mpv_node &entry) {
        const mpv_node *time = valueIn(entry, "time");
        const qint64 startMs = time && time->format == MPV_FORMAT_DOUBLE ? qRound64(time->u.double_ * 1000) : 0;
        chapters.append({textIn(entry, "title"), std::max<qint64>(0, startMs)});
    });
    if (!chapters.isEmpty()) {
        chapters.first().startMs = 0; // Some files start the first a little late.
    } else {
        // Downloads often keep the description, which can list chapters.
        for (const char *key : {"metadata/by-key/description", "metadata/by-key/synopsis", "metadata/by-key/comment"}) {
            char *text = mpv_get_property_string(m_mpv.get(), key);
            chapters = chaptersFromDescription(QString::fromUtf8(text));
            mpv_free(text);
            if (!chapters.isEmpty())
                break;
        }
    }
    setChapters(chapters);
}

void MpvPlaybackEngine::setChapters(const QList<Chapter> &chapters)
{
    if (chapters == m_chapters)
        return;
    m_chapters = chapters;
    emit chaptersChanged();
}

void MpvPlaybackEngine::setHasVideo(bool hasVideo)
{
    if (m_hasVideo == hasVideo)
        return;
    m_hasVideo = hasVideo;
    emit hasVideoChanged(hasVideo);
}

} // namespace tempest
