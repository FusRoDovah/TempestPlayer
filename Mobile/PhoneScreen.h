#pragma once

#include <QCoreApplication>
#include <QJniObject>
#include <QObject>

namespace tempest {

/// What only Android can do with the app: keep the screen on and turned
/// sideways for a video, and leave the app.
class PhoneScreen : public QObject {
    Q_OBJECT

public:
    using QObject::QObject;

    Q_INVOKABLE void setWatching(bool watching)
    {
        QNativeInterface::QAndroidApplication::runOnAndroidMainThread([watching] {
            const QJniObject activity = QNativeInterface::QAndroidApplication::context();
            constexpr jint kSensorLandscape = 6;
            constexpr jint kUnspecified = -1;
            constexpr jint kKeepScreenOn = 0x80;
            activity.callMethod<void>("setRequestedOrientation", "(I)V", watching ? kSensorLandscape : kUnspecified);
            const QJniObject window = activity.callObjectMethod("getWindow", "()Landroid/view/Window;");
            if (window.isValid())
                window.callMethod<void>(watching ? "addFlags" : "clearFlags", "(I)V", kKeepScreenOn);
        });
    }

    /// Shows what was there before, and keeps the app as it is.
    Q_INVOKABLE void leave()
    {
        QNativeInterface::QAndroidApplication::runOnAndroidMainThread([] {
            const QJniObject activity = QNativeInterface::QAndroidApplication::context();
            activity.callMethod<jboolean>("moveTaskToBack", "(Z)Z", jboolean(true));
        });
    }
};

} // namespace tempest
