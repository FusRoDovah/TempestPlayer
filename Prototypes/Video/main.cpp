// Usage: video_prototype <file> [--seconds N] [--stress] [--shots <folder>]
//
// Plays a file silently, prints one JSON line of measurements every ten
// seconds and a summary at the end. Exit code 0 means nothing went wrong.

#include "MpvVideoItem.h"

#include <QCommandLineParser>
#include <QDir>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QTimer>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dxgi1_4.h>
#include <psapi.h>
#include <wrl/client.h>

#include <cstdio>

using namespace tempest;

namespace {

double number(const MpvHandle &mpv, const char *name)
{
    double value = -1;
    mpv_get_property(mpv.get(), name, MPV_FORMAT_DOUBLE, &value);
    return value;
}

QString text(const MpvHandle &mpv, const char *name)
{
    char *value = mpv_get_property_string(mpv.get(), name);
    const QString result = QString::fromUtf8(value);
    mpv_free(value);
    return result;
}

double processMemoryMb()
{
    PROCESS_MEMORY_COUNTERS_EX counters{};
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&counters),
                         sizeof(counters));
    return double(counters.PrivateUsage) / (1024 * 1024);
}

double videoMemoryMb()
{
    using Microsoft::WRL::ComPtr;
    ComPtr<IDXGIFactory4> factory;
    ComPtr<IDXGIAdapter1> adapter;
    ComPtr<IDXGIAdapter3> adapter3;
    DXGI_QUERY_VIDEO_MEMORY_INFO info{};
    if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))
        && SUCCEEDED(factory->EnumAdapters1(0, &adapter)) && SUCCEEDED(adapter.As(&adapter3)))
        adapter3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info);
    return double(info.CurrentUsage) / (1024 * 1024);
}

void print(const QJsonObject &object)
{
    std::printf("%s\n", QJsonDocument(object).toJson(QJsonDocument::Compact).constData());
    std::fflush(stdout);
}

} // namespace

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QCommandLineParser parser;
    parser.addPositionalArgument(QStringLiteral("file"), QStringLiteral("Video to play"));
    parser.addOptions({
        {QStringLiteral("seconds"), QStringLiteral("How long to run"), QStringLiteral("n"), QStringLiteral("15")},
        {QStringLiteral("stress"), QStringLiteral("Resize and switch fullscreen 50 times each")},
        {QStringLiteral("shots"), QStringLiteral("Save window images here"), QStringLiteral("folder")},
    });
    parser.process(app);
    if (parser.positionalArguments().size() != 1)
        parser.showHelp(2);

    qmlRegisterType<MpvVideoItem>("Prototype", 1, 0, "VideoItem");
    QQmlApplicationEngine engine(QUrl(QStringLiteral("qrc:/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    auto *video = window->findChild<MpvVideoItem *>(QStringLiteral("video"));

    const MpvHandle mpv = createMpv();
    if (!mpv)
        return 1;
    mpv_set_property_string(mpv.get(), "loop-file", "inf");
    mpv_set_property_string(mpv.get(), "volume", "0");
    // mpv only turns on subtitles by itself if the file marks them as default.
    mpv_set_property_string(mpv.get(), "sid", "1");
    mpv_request_log_messages(mpv.get(), "warn");

    int problems = 0;
    QObject::connect(video, &MpvVideoItem::rendererFailed, &app, [] { QCoreApplication::exit(1); });
    QObject::connect(video, &MpvVideoItem::rendererReady, &app, [&] {
        const QByteArray file = parser.positionalArguments().constFirst().toUtf8();
        const char *command[] = {"loadfile", file.constData(), nullptr};
        mpv_command_async(mpv.get(), 0, command);
    });
    video->setMpv(mpv);

    QTimer events;
    QObject::connect(&events, &QTimer::timeout, &app, [&] {
        for (;;) {
            const mpv_event *event = mpv_wait_event(mpv.get(), 0);
            if (event->event_id == MPV_EVENT_NONE)
                return;
            if (event->event_id == MPV_EVENT_LOG_MESSAGE) {
                const auto *message = static_cast<mpv_event_log_message *>(event->data);
                ++problems;
                print({{QStringLiteral("mpv"), QString::fromUtf8(message->prefix) + QStringLiteral(": ")
                                                   + QString::fromUtf8(message->text).trimmed()}});
            } else if (event->event_id == MPV_EVENT_END_FILE) {
                const auto *end = static_cast<mpv_event_end_file *>(event->data);
                if (end->reason == MPV_END_FILE_REASON_ERROR) {
                    print({{QStringLiteral("error"), QString::fromUtf8(mpv_error_string(end->error))}});
                    QCoreApplication::exit(1);
                }
            }
        }
    });
    events.start(50);

    QElapsedTimer clock;
    clock.start();
    const auto measure = [&] {
        return QJsonObject{
            {QStringLiteral("seconds"), double(clock.elapsed() / 1000)},
            {QStringLiteral("position"), number(mpv, "time-pos")},
            {QStringLiteral("hwdec"), text(mpv, "hwdec-current")},
            {QStringLiteral("size"), QStringLiteral("%1x%2").arg(number(mpv, "width")).arg(number(mpv, "height"))},
            {QStringLiteral("fps"), number(mpv, "estimated-vf-fps")},
            {QStringLiteral("subtitle"), text(mpv, "current-tracks/sub/codec")},
            {QStringLiteral("droppedByOutput"), number(mpv, "frame-drop-count")},
            {QStringLiteral("droppedByDecoder"), number(mpv, "decoder-frame-drop-count")},
            {QStringLiteral("memoryMb"), processMemoryMb()},
            {QStringLiteral("videoMemoryMb"), videoMemoryMb()},
        };
    };
    QTimer report;
    QObject::connect(&report, &QTimer::timeout, &app, [&] { print(measure()); });
    report.start(10'000);

    const auto saveShot = [&](const QString &name) {
        if (!parser.isSet(QStringLiteral("shots")))
            return;
        const QDir folder(parser.value(QStringLiteral("shots")));
        folder.mkpath(QStringLiteral("."));
        window->grabWindow().save(folder.filePath(name));
    };
    QTimer::singleShot(4000, &app, [&] { saveShot(QStringLiteral("window.png")); });

    int step = 0;
    QTimer stress;
    QObject::connect(&stress, &QTimer::timeout, &app, [&] {
        if (step < 50) {
            window->resize(640 + (step * 137) % 1200, 360 + (step * 89) % 700);
        } else if (step < 100) {
            window->setVisibility(step % 2 == 0 ? QWindow::FullScreen : QWindow::Windowed);
        } else {
            stress.stop();
            window->resize(1280, 720);
            QTimer::singleShot(1000, &app, [&] { saveShot(QStringLiteral("after-stress.png")); });
        }
        ++step;
    });
    if (parser.isSet(QStringLiteral("stress")))
        QTimer::singleShot(5000, &stress, [&] { stress.start(200); });

    QTimer::singleShot(parser.value(QStringLiteral("seconds")).toInt() * 1000, &app,
                       &QCoreApplication::quit);
    const int result = app.exec();
    QJsonObject summary = measure();
    summary.insert(QStringLiteral("stressSteps"), step);
    summary.insert(QStringLiteral("mpvWarnings"), problems);
    print(summary);
    return result;
}
