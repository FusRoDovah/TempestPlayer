#include "WindowsMediaControls.h"

#include <QFile>
#include <QLoggingCategory>

#include <algorithm>
#include <chrono>
#include <optional>

#include <windows.h>
#include <SystemMediaTransportControlsInterop.h>
#include <shcore.h>
#include <shlwapi.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Storage.Streams.h>

namespace media = winrt::Windows::Media;
namespace streams = winrt::Windows::Storage::Streams;

namespace tempest {
namespace {

Q_LOGGING_CATEGORY(lcControls, "tempest.mediacontrols")

media::MediaPlaybackStatus statusFor(PlaybackState state)
{
    switch (state) {
    case PlaybackState::Playing: return media::MediaPlaybackStatus::Playing;
    case PlaybackState::Paused: return media::MediaPlaybackStatus::Paused;
    case PlaybackState::Loading:
    case PlaybackState::Buffering: return media::MediaPlaybackStatus::Changing;
    case PlaybackState::Stopped:
    case PlaybackState::Failed: break;
    }
    return media::MediaPlaybackStatus::Stopped;
}

streams::RandomAccessStreamReference pictureFrom(const QString &path)
{
    QFile file(path);
    if (path.isEmpty() || !file.open(QIODevice::ReadOnly))
        return nullptr;
    const QByteArray bytes = file.readAll();
    winrt::com_ptr<IStream> memory;
    memory.attach(SHCreateMemStream(reinterpret_cast<const BYTE *>(bytes.constData()), UINT(bytes.size())));
    if (!memory)
        return nullptr;
    streams::IRandomAccessStream stream{nullptr};
    winrt::check_hresult(CreateRandomAccessStreamOverStream(
        memory.get(), BSOS_DEFAULT, winrt::guid_of<streams::IRandomAccessStream>(), winrt::put_abi(stream)));
    return streams::RandomAccessStreamReference::CreateFromStream(stream);
}

} // namespace

struct WindowsMediaControls::Private {
    media::SystemMediaTransportControls controls{nullptr};
    media::SystemMediaTransportControls::ButtonPressed_revoker buttonPressed;
    media::SystemMediaTransportControls::PlaybackPositionChangeRequested_revoker seekRequested;
    std::optional<Item> item;

    /// Windows can refuse any of these calls; playback goes on without them.
    template <typename Change>
    void change(Change &&apply)
    {
        if (!controls)
            return;
        try {
            apply();
        } catch (const winrt::hresult_error &error) {
            qCWarning(lcControls, "Windows media controls: 0x%08x", unsigned(error.code()));
        }
    }
};

WindowsMediaControls::WindowsMediaControls(quintptr window, QObject *parent)
    : IMediaControls(parent), d(std::make_unique<Private>())
{
    try {
        const auto interop =
            winrt::get_activation_factory<media::SystemMediaTransportControls, ISystemMediaTransportControlsInterop>();
        winrt::check_hresult(interop->GetForWindow(reinterpret_cast<HWND>(window),
                                                   winrt::guid_of<media::SystemMediaTransportControls>(),
                                                   winrt::put_abi(d->controls)));
        d->controls.IsEnabled(false);
        d->controls.IsPlayEnabled(true);
        d->controls.IsPauseEnabled(true);
        d->controls.IsStopEnabled(true);
        d->controls.IsPreviousEnabled(true);

        // Windows calls these on a thread of its own; invokeMethod() brings
        // them to this object's thread.
        d->buttonPressed = d->controls.ButtonPressed(winrt::auto_revoke, [this](const auto &, const auto &args) {
            const auto button = args.Button();
            QMetaObject::invokeMethod(this, [this, button] {
                switch (button) {
                case media::SystemMediaTransportControlsButton::Play: return emit playRequested();
                case media::SystemMediaTransportControlsButton::Pause: return emit pauseRequested();
                case media::SystemMediaTransportControlsButton::Stop: return emit stopRequested();
                case media::SystemMediaTransportControlsButton::Next: return emit nextRequested();
                case media::SystemMediaTransportControlsButton::Previous: return emit previousRequested();
                default: return;
                }
            }, Qt::QueuedConnection);
        });
        d->seekRequested = d->controls.PlaybackPositionChangeRequested(
            winrt::auto_revoke, [this](const auto &, const auto &args) {
                const qint64 positionMs =
                    std::chrono::duration_cast<std::chrono::milliseconds>(args.RequestedPlaybackPosition()).count();
                QMetaObject::invokeMethod(this, [this, positionMs] { emit seekRequested(positionMs); },
                                          Qt::QueuedConnection);
            });
    } catch (const winrt::hresult_error &error) {
        qCWarning(lcControls, "Windows media controls are not available: 0x%08x", unsigned(error.code()));
        d->controls = nullptr;
    }
}

WindowsMediaControls::~WindowsMediaControls()
{
    clear();
}

void WindowsMediaControls::setItem(const Item &item)
{
    if (d->item == item)
        return;
    d->item = item;
    d->change([&] {
        auto updater = d->controls.DisplayUpdater();
        updater.ClearAll();
        const auto text = [](const QString &string) { return winrt::hstring(string.toStdWString()); };
        if (item.isVideo) {
            updater.Type(media::MediaPlaybackType::Video);
            updater.VideoProperties().Title(text(item.title));
            updater.VideoProperties().Subtitle(text(item.artist));
        } else {
            updater.Type(media::MediaPlaybackType::Music);
            updater.MusicProperties().Title(text(item.title));
            updater.MusicProperties().Artist(text(item.artist));
            updater.MusicProperties().AlbumTitle(text(item.album));
        }
        if (const auto picture = pictureFrom(item.artworkPath))
            updater.Thumbnail(picture);
        updater.Update();
        d->controls.IsEnabled(true);
    });
}

void WindowsMediaControls::clear()
{
    d->item.reset();
    d->change([&] {
        d->controls.DisplayUpdater().ClearAll();
        d->controls.DisplayUpdater().Update();
        d->controls.IsEnabled(false);
    });
}

void WindowsMediaControls::setState(PlaybackState state)
{
    d->change([&] { d->controls.PlaybackStatus(statusFor(state)); });
}

void WindowsMediaControls::setTimeline(qint64 positionMs, qint64 durationMs)
{
    d->change([&] {
        using std::chrono::milliseconds;
        const milliseconds end{std::max<qint64>(0, durationMs)};
        media::SystemMediaTransportControlsTimelineProperties timeline;
        timeline.StartTime(milliseconds{0});
        timeline.MinSeekTime(milliseconds{0});
        timeline.EndTime(end);
        timeline.MaxSeekTime(end);
        timeline.Position(std::clamp(milliseconds{positionMs}, milliseconds{0}, end));
        d->controls.UpdateTimelineProperties(timeline);
    });
}

void WindowsMediaControls::setSpeed(double speed)
{
    d->change([&] { d->controls.PlaybackRate(speed); });
}

void WindowsMediaControls::setCanGoNext(bool canGoNext)
{
    d->change([&] { d->controls.IsNextEnabled(canGoNext); });
}

} // namespace tempest
