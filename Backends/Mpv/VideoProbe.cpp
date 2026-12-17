#include "VideoProbe.h"

#include <QDeadlineTimer>
#include <QDir>
#include <QFile>

#include <chrono>
#include <cstring>

using namespace std::chrono_literals;

namespace tempest {
namespace {

constexpr auto kTimeLimit = 20s; // For slow network drives.

MpvHandle createProbe()
{
    MpvHandle mpv = createMpv(MpvMode::Headless);
    if (!mpv)
        return nullptr;
    for (const auto &[name, value] : {
             std::pair{"pause", "yes"},
             {"start", "10%"}, // The very beginning is often black.
             {"hr-seek", "no"},
             {"hwdec", "no"},
             {"aid", "no"},
             {"sid", "no"},
             {"sub-auto", "no"},
             {"audio-file-auto", "no"},
             {"prefetch-playlist", "no"},
         }) {
        mpv_set_property_string(mpv.get(), name, value);
    }
    return mpv;
}

QString textOf(const MpvHandle &mpv, const char *property)
{
    char *value = mpv_get_property_string(mpv.get(), property);
    const QString text = QString::fromUtf8(value);
    mpv_free(value);
    return text;
}

qint64 numberOf(const MpvHandle &mpv, const char *property)
{
    int64_t number = 0;
    mpv_get_property(mpv.get(), property, MPV_FORMAT_INT64, &number);
    return number;
}

} // namespace

std::optional<VideoMetadata> VideoProbe::readVideo(const QString &path)
{
    if (!m_mpv)
        m_mpv = createProbe();
    if (!m_mpv)
        return std::nullopt;

    std::optional<VideoMetadata> video;
    if (open(path)) {
        double duration = 0;
        mpv_get_property(m_mpv.get(), "duration", MPV_FORMAT_DOUBLE, &duration);
        video = VideoMetadata{
            .durationMs = qRound64(duration * 1000),
            .width = static_cast<int>(numberOf(m_mpv, "video-params/dw")),
            .height = static_cast<int>(numberOf(m_mpv, "video-params/dh")),
            .codec = textOf(m_mpv, "current-tracks/video/codec"),
            .picture = takePicture(),
        };
    }
    // Close the file, so that it can be moved or deleted.
    const char *stop[] = {"stop", nullptr};
    mpv_command(m_mpv.get(), stop);
    return video;
}

/// Waits until a picture of the video is decoded.
bool VideoProbe::open(const QString &path)
{
    const QByteArray file = QDir::toNativeSeparators(path).toUtf8();
    const char *load[] = {"loadfile", file.constData(), nullptr};
    mpv_node result;
    if (mpv_command_ret(m_mpv.get(), load, &result) < 0)
        return false;
    int64_t entry = -1;
    for (int i = 0; result.format == MPV_FORMAT_NODE_MAP && i < result.u.list->num; ++i) {
        if (std::strcmp(result.u.list->keys[i], "playlist_entry_id") == 0)
            entry = result.u.list->values[i].u.int64;
    }
    mpv_free_node_contents(&result);

    // Events of the previous file can still arrive.
    bool started = false;
    const QDeadlineTimer deadline(kTimeLimit);
    while (!deadline.hasExpired()) {
        const mpv_event *event = mpv_wait_event(m_mpv.get(), 0.5);
        switch (event->event_id) {
        case MPV_EVENT_START_FILE:
            started = static_cast<mpv_event_start_file *>(event->data)->playlist_entry_id == entry;
            break;
        case MPV_EVENT_END_FILE:
            if (static_cast<mpv_event_end_file *>(event->data)->playlist_entry_id == entry)
                return false;
            break;
        case MPV_EVENT_PLAYBACK_RESTART:
            if (started)
                return true;
            break;
        case MPV_EVENT_SHUTDOWN:
            return false;
        default:
            break;
        }
    }
    return false;
}

QByteArray VideoProbe::takePicture()
{
    const QString path = m_pictures.filePath(QStringLiteral("picture.jpg"));
    const QByteArray target = path.toUtf8();
    const char *screenshot[] = {"screenshot-to-file", target.constData(), "video", nullptr};
    QFile picture(path);
    if (mpv_command(m_mpv.get(), screenshot) < 0 || !picture.open(QIODevice::ReadOnly))
        return {};
    const QByteArray data = picture.readAll();
    picture.close();
    picture.remove();
    return data;
}

} // namespace tempest
