#include "YouTubePage.h"

#include <QJsonDocument>
#include <QJsonObject>

namespace tempest {

QByteArray youTubePage(const YouTubePageOptions &options)
{
    // See https://developers.google.com/youtube/player_parameters
    QJsonObject parameters{
        {QStringLiteral("autoplay"), options.startPaused ? 0 : 1},
        {QStringLiteral("fs"), 0}, // The application has its own fullscreen.
        {QStringLiteral("playsinline"), 1},
        {QStringLiteral("rel"), 0},
        {QStringLiteral("start"), options.link.startMs / 1000},
    };
    if (!options.link.listId.isEmpty()) {
        parameters.insert(QStringLiteral("listType"), QStringLiteral("playlist"));
        parameters.insert(QStringLiteral("list"), options.link.listId);
    }
    const QJsonObject settings{
        {QStringLiteral("video"), options.link.videoId},
        {QStringLiteral("volume"), qRound(options.volume * 100)},
        {QStringLiteral("speed"), options.speed},
        {QStringLiteral("parameters"), parameters},
    };

    static const QByteArray page = R"page(<!doctype html>
<html><head><meta charset="utf-8"><title>TempestPlayer</title>
<style>html, body, #player { margin: 0; width: 100%; height: 100%; background: #000; overflow: hidden; border: 0 }</style>
</head><body><div id="player"></div>
<script>
const settings = SETTINGS;
let player = null, ready = false, seeks = 0;
function report(more) {
    const state = { seeks, ...more };
    if (ready) {
        const list = player.getPlaylist() || [];
        state.state = player.getPlayerState();
        state.position = player.getCurrentTime() || 0;
        state.duration = player.getDuration() || 0;
        state.title = (player.getVideoData() || {}).title || "";
        state.last = list.length === 0 || player.getPlaylistIndex() === list.length - 1;
    }
    fetch(location.href, { method: "POST", body: JSON.stringify(state) }).catch(() => {});
}
const tp = {
    play: () => ready && player.playVideo(),
    pause: () => ready && player.pauseVideo(),
    seek: (number, seconds) => { seeks = number; if (ready) player.seekTo(seconds, true); },
    volume: percent => { if (ready) { player.setVolume(percent); if (percent > 0) player.unMute(); } },
    speed: rate => ready && player.setPlaybackRate(rate)
};
function onYouTubeIframeAPIReady() {
    const options = {
        width: "100%", height: "100%", host: "https://www.youtube-nocookie.com",
        playerVars: { ...settings.parameters, origin: location.origin },
        events: {
            onReady: () => {
                ready = true;
                tp.volume(settings.volume);
                if (settings.speed !== 1) tp.speed(settings.speed);
                report({ ready: true });
                setInterval(report, 250);
            },
            onStateChange: () => report(),
            onAutoplayBlocked: () => report(),
            onError: event => report({ error: event.data })
        }
    };
    if (settings.video) options.videoId = settings.video;
    player = new YT.Player("player", options);
}
</script>
<script src="https://www.youtube.com/iframe_api" onerror="report({ error: 'offline' })"></script>
</body></html>
)page";
    QByteArray result = page;
    return result.replace("SETTINGS", QJsonDocument(settings).toJson(QJsonDocument::Compact));
}

} // namespace tempest
