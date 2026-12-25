#include "AndroidMediaControls.h"

#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QMutex>

namespace tempest {
namespace {

constexpr auto kClass = "io/github/fusrodovah/tempestplayer/MediaControls";

QMutex s_mutex;
AndroidMediaControls *s_controls = nullptr;

/// Called on Android's main thread. The numbers are in MediaControls.java.
void onCommand(JNIEnv *, jclass, jint command, jlong value)
{
    const QMutexLocker lock(&s_mutex);
    if (!s_controls)
        return;
    QMetaObject::invokeMethod(s_controls, [controls = s_controls, command, value] {
        switch (command) {
        case 0: emit controls->playRequested(); break;
        case 1: emit controls->pauseRequested(); break;
        case 2: emit controls->stopRequested(); break;
        case 3: emit controls->nextRequested(); break;
        case 4: emit controls->previousRequested(); break;
        case 5: emit controls->seekRequested(value); break;
        default: break;
        }
    }, Qt::QueuedConnection);
}

} // namespace

AndroidMediaControls::AndroidMediaControls(QObject *parent)
{
    setParent(parent);
    s_controls = this;
    const JNINativeMethod methods[]{{"command", "(IJ)V", reinterpret_cast<void *>(&onCommand)}};
    if (!QJniEnvironment().registerNativeMethods(kClass, methods, 1))
        qWarning("The media controls cannot answer");
    QJniObject::callStaticMethod<void>(kClass, "start", "(Landroid/content/Context;)V",
                                       QNativeInterface::QAndroidApplication::context().object());
}

AndroidMediaControls::~AndroidMediaControls()
{
    const QMutexLocker lock(&s_mutex);
    s_controls = nullptr;
}

void AndroidMediaControls::setItem(const Item &item)
{
    const auto text = [](const QString &string) { return QJniObject::fromString(string); };
    QJniObject::callStaticMethod<void>(kClass, "setItem",
                                       "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Z)V",
                                       text(item.title).object<jstring>(), text(item.artist).object<jstring>(),
                                       text(item.album).object<jstring>(), text(item.artworkPath).object<jstring>(),
                                       jboolean(item.isVideo));
}

void AndroidMediaControls::clear()
{
    QJniObject::callStaticMethod<void>(kClass, "clear", "()V");
}

void AndroidMediaControls::setState(PlaybackState state)
{
    int number = 0;
    switch (state) {
    case PlaybackState::Stopped:
    case PlaybackState::Failed: number = 0; break;
    case PlaybackState::Paused: number = 1; break;
    case PlaybackState::Playing: number = 2; break;
    case PlaybackState::Loading:
    case PlaybackState::Buffering: number = 3; break;
    }
    QJniObject::callStaticMethod<void>(kClass, "setState", "(I)V", jint(number));
}

void AndroidMediaControls::setTimeline(qint64 positionMs, qint64 durationMs)
{
    QJniObject::callStaticMethod<void>(kClass, "setTimeline", "(JJ)V", jlong(positionMs), jlong(durationMs));
}

void AndroidMediaControls::setSpeed(double speed)
{
    QJniObject::callStaticMethod<void>(kClass, "setSpeed", "(F)V", jfloat(speed));
}

void AndroidMediaControls::setCanGoNext(bool canGoNext)
{
    QJniObject::callStaticMethod<void>(kClass, "setCanGoNext", "(Z)V", jboolean(canGoNext));
}

} // namespace tempest
