#include "PhoneMedia.h"

#include <QDir>
#include <QGuiApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QUrl>

namespace tempest {
namespace {

using AndroidApp = QNativeInterface::QAndroidApplication;

/// Before Android 13 one permission covered every kind of file.
QString permissionFor(const QString &kind)
{
    return AndroidApp::sdkVersion() >= 33 ? QStringLiteral("android.permission.READ_MEDIA_") + kind
                                          : QStringLiteral("android.permission.READ_EXTERNAL_STORAGE");
}

bool isGranted(const QString &permission)
{
    const QJniObject context = AndroidApp::context();
    return context.callMethod<jint>("checkSelfPermission", "(Ljava/lang/String;)I",
                                    QJniObject::fromString(permission).object<jstring>()) == 0;
}

/// The phone's own storage, then memory cards.
QStringList storages()
{
    QStringList result;
    const QJniObject context = AndroidApp::context();
    const QJniObject own = context.callObjectMethod("getExternalFilesDirs", "(Ljava/lang/String;)[Ljava/io/File;", nullptr);
    QJniEnvironment env;
    const auto array = own.object<jobjectArray>();
    for (jsize i = 0; array && i < env->GetArrayLength(array); ++i) {
        const QJniObject folder = QJniObject::fromLocalRef(env->GetObjectArrayElement(array, i));
        if (!folder.isValid()) // A card that is not ready.
            continue;
        const QString path = folder.callObjectMethod("getAbsolutePath", "()Ljava/lang/String;").toString();
        if (const qsizetype end = path.indexOf(u"/Android/"); end > 0)
            result.append(path.first(end));
    }
    return result;
}

} // namespace

PhoneMedia::PhoneMedia(QObject *parent)
    : QObject(parent), m_music{permissionFor(QStringLiteral("AUDIO"))}, m_videos{permissionFor(QStringLiteral("VIDEO"))}
{
    look();
    // The question covers the app, and so do Android's settings.
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive)
            look();
    });
}

void PhoneMedia::look()
{
    bool isNew = false;
    for (Access *access : {&m_music, &m_videos}) {
        const bool allowed = isGranted(access->permission);
        const bool refused = access->asked && !allowed;
        isNew |= allowed != access->allowed || refused != access->refused;
        access->allowed = allowed;
        access->refused = refused;
    }
    if (isNew)
        emit changed();
}

void PhoneMedia::askForMusic() { ask(m_music); }

void PhoneMedia::askForVideos() { ask(m_videos); }

void PhoneMedia::ask(Access &access)
{
    access.asked = true;
    AndroidApp::runOnAndroidMainThread([permission = access.permission] {
        QJniEnvironment env;
        const auto names = env->NewObjectArray(1, env->FindClass("java/lang/String"), QJniObject::fromString(permission).object<jstring>());
        const QJniObject activity = AndroidApp::context();
        activity.callMethod<void>("requestPermissions", "([Ljava/lang/String;I)V", names, jint(1));
        env->DeleteLocalRef(names);
    });
}

void PhoneMedia::openSettings()
{
    AndroidApp::runOnAndroidMainThread([] {
        const QJniObject activity = AndroidApp::context();
        const QJniObject uri = QJniObject::callStaticObjectMethod(
            "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
            QJniObject::fromString(QStringLiteral("package:") + activity.callObjectMethod("getPackageName", "()Ljava/lang/String;").toString()).object<jstring>());
        const QJniObject intent("android/content/Intent", "(Ljava/lang/String;Landroid/net/Uri;)V",
                                QJniObject::fromString(QStringLiteral("android.settings.APPLICATION_DETAILS_SETTINGS")).object<jstring>(),
                                uri.object());
        activity.callMethod<void>("startActivity", "(Landroid/content/Intent;)V", intent.object());
    });
}

QVariantList PhoneMedia::folders() const
{
    QVariantList result;
    const QStringList roots = storages();
    for (const QString &root : roots) {
        const QStringList names = QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
        for (const QString &name : names) {
            if (name == u"Android") // Of the apps; nobody else may look there.
                continue;
            result.append(QVariantMap{
                {QStringLiteral("name"), root == roots.constFirst() ? name : tr("%1 (memory card)").arg(name)},
                {QStringLiteral("path"), root + u'/' + name},
            });
        }
    }
    return result;
}

QStringList PhoneMedia::usualFolders() const
{
    QStringList result;
    for (const QString &root : storages()) {
        for (const char *name : {"Music", "Movies", "Download"}) {
            const QString path = root + u'/' + QLatin1String(name);
            if (QDir(path).exists())
                result.append(path);
        }
    }
    return result;
}

} // namespace tempest
