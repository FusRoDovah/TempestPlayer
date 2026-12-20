#include "MangayomiExtensions.h"

#include "ScriptRuntime.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSaveFile>

#include <algorithm>
#include <chrono>

using namespace std::chrono_literals;

namespace tempest {
namespace {

Q_LOGGING_CATEGORY(lcExtensions, "tempest.extensions")

constexpr qint64 kLargestIndex = 16 * 1024 * 1024;
constexpr qint64 kLargestScript = 4 * 1024 * 1024;

constexpr int kJavaScript = 1; // Mangayomi's numbers.
constexpr int kVideos = 1;

constexpr char kInfoEnding[] = ".json";
constexpr char kCodeEnding[] = ".js";
constexpr char kSettingsEnding[] = ".settings.json";

/// Scripts must not be changed on their way here. Only a server on this
/// computer, for developing, may do without encryption.
bool isSafe(const QUrl &address)
{
    return address.scheme() == u"https"
        || (address.scheme() == u"http" && (address.host() == u"localhost" || QHostAddress(address.host()).isLoopback()));
}

/// A list from a file on this computer may also name scripts there. One from
/// the internet may not, nor may a list here point to another computer.
bool isSafe(const QUrl &code, const QUrl &index)
{
    return isSafe(code) || (index.isLocalFile() && code.isLocalFile() && code.host() == index.host());
}

/// An entry that does not say where its script is belongs to the script next
/// to its file, as in the folder of installed extensions.
QUrl codeAddress(const QString &address, const QUrl &index)
{
    if (!address.isEmpty())
        return index.resolved(QUrl(address));
    if (!index.isLocalFile())
        return {};
    const QFileInfo file(index.toLocalFile());
    return QUrl::fromLocalFile(file.dir().filePath(file.completeBaseName() + QLatin1String(kCodeEnding)));
}

ExtensionInfo readEntry(const QJsonObject &entry, const QUrl &index)
{
    const QString name = entry.value(u"name").toString().trimmed();
    const QString language = entry.value(u"lang").toString();
    const QUrl code = codeAddress(entry.value(u"sourceCodeUrl").toString(), index);
    // The ID is part of file names, so it is never taken as text.
    QString id = QString::number(entry.value(u"id").toInteger());
    if (id == u"0")
        id = QString::fromLatin1(QCryptographicHash::hash((language + u'\n' + name + u'\n' + code.toString()).toUtf8(),
                                                         QCryptographicHash::Sha1).toHex().first(16));
    return {
        .id = id,
        .name = name,
        .language = language,
        .version = entry.value(u"version").toString(),
        .website = entry.value(u"baseUrl").toString(),
        .icon = entry.value(u"iconUrl").toString(),
        .code = code,
        .adult = entry.value(u"isNsfw").toBool(),
        .own = index.isEmpty() && entry.value(u"tempestOwn").toBool(), // A repository cannot claim that.
        .entry = entry,
    };
}

bool isSupported(const QJsonObject &entry)
{
    const int kind = entry.value(u"itemType").toInt(entry.value(u"isManga").toBool(true) ? 0 : kVideos);
    return entry.value(u"sourceCodeLanguage").toInt() == kJavaScript && kind == kVideos;
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool writeFile(const QString &path, const QByteArray &data)
{
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit();
}

} // namespace

MangayomiExtensions::MangayomiExtensions(const QString &folder, QObject *parent)
    : QObject(parent), m_folder(folder), m_network(new QNetworkAccessManager(this)), m_scripts(new QObject)
{
    readFolder();
    m_thread.setObjectName(QStringLiteral("extensions"));
    m_scripts->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_scripts, &QObject::deleteLater);
    m_thread.start();
}

MangayomiExtensions::~MangayomiExtensions()
{
    m_stopping = true;
    m_thread.quit();
    m_thread.wait();
}

QList<ExtensionInfo> MangayomiExtensions::installed() const
{
    QList<ExtensionInfo> result;
    for (const Installed &extension : m_installed)
        result.append(extension.info);
    std::ranges::stable_sort(result, [](const ExtensionInfo &a, const ExtensionInfo &b) {
        return a.name.localeAwareCompare(b.name) < 0;
    });
    return result;
}

void MangayomiExtensions::fetchIndex(const QUrl &repository, IndexDone done)
{
    download(repository, kLargestIndex, [repository, done = std::move(done)](const QByteArray &data, const QString &error) {
        if (!error.isEmpty())
            return done({}, error);
        const std::optional<ExtensionIndex> index = readIndex(data, repository);
        done(index.value_or(ExtensionIndex{}), index ? QString() : repository.isLocalFile() ? tr("This file has no list of extensions.")
                                                                           : tr("This address has no list of extensions."));
    });
}

std::optional<ExtensionIndex> MangayomiExtensions::readIndex(const QByteArray &json, const QUrl &address)
{
    const QJsonDocument document = QJsonDocument::fromJson(json);
    QJsonArray entries = document.array();
    if (document.isObject() && document[u"sourceCodeLanguage"].isDouble())
        entries.append(document.object()); // A single extension.
    else if (!document.isArray())
        return std::nullopt;
    ExtensionIndex index;
    for (const QJsonValue &value : std::as_const(entries)) {
        const QJsonObject entry = value.toObject();
        const ExtensionInfo info = readEntry(entry, address);
        if (info.name.isEmpty())
            continue;
        if (isSupported(entry) && isSafe(info.code, address))
            index.extensions.append(info);
        else
            ++index.unsupported;
    }
    return index;
}

void MangayomiExtensions::install(const ExtensionInfo &extension, InstallDone done)
{
    download(extension.code, kLargestScript, [this, extension, done = std::move(done)](const QByteArray &code, const QString &error) {
        if (!error.isEmpty())
            return done(error);
        done(keep(extension, code));
    });
}

QString MangayomiExtensions::keep(const ExtensionInfo &extension, const QByteArray &code)
{
    Installed installed = m_installed.value(extension.id);
    installed.info = extension;
    installed.code = code;
    if (!save(installed))
        return tr("The extension could not be saved.");
    m_installed.insert(extension.id, installed);
    unload(extension.id);
    return {};
}

QString MangayomiExtensions::saveOwn(const ExtensionInfo &extension, const QString &script)
{
    // The ID becomes a file name.
    bool isNumber = false;
    extension.id.toLongLong(&isNumber);
    Q_ASSERT(isNumber);
    return isNumber ? keep(extension, script.toUtf8()) : tr("The extension could not be saved.");
}

QString MangayomiExtensions::script(const QString &id) const
{
    return QString::fromUtf8(m_installed.value(id).code);
}

void MangayomiExtensions::remove(const QString &id)
{
    if (m_installed.remove(id) == 0)
        return;
    unload(id);
    for (const char *ending : {kInfoEnding, kCodeEnding, kSettingsEnding})
        QFile::remove(path(id, ending));
}

void MangayomiExtensions::call(const QString &id, const QString &method, const QJsonArray &arguments, CallDone done)
{
    const auto extension = m_installed.constFind(id);
    if (extension == m_installed.constEnd())
        return done({}, tr("This extension is not installed."));

    ScriptRuntime::Setup setup{
        .name = extension->info.name,
        .code = extension->code,
        .source = extension->info.entry,
        .options = extension->options,
        .stored = extension->stored,
        .store = [this, id](const QJsonObject &stored) { // Runs in the thread.
            QMetaObject::invokeMethod(this, [this, id, stored] {
                if (const auto found = m_installed.find(id); found != m_installed.end()) {
                    found->stored = stored;
                    saveSettings(id);
                }
            });
        },
        .stopping = &m_stopping,
    };
    auto answer = [this, done = std::move(done)](const QJsonValue &result, const QString &error) {
        QMetaObject::invokeMethod(this, [done, result, error] { done(result, error); }, Qt::QueuedConnection);
    };
    QMetaObject::invokeMethod(
        m_scripts,
        [scripts = m_scripts, id, method, arguments, setup = std::move(setup), answer = std::move(answer)] {
            auto *runtime = scripts->findChild<ScriptRuntime *>(id, Qt::FindDirectChildrenOnly);
            if (!runtime) {
                runtime = new ScriptRuntime(setup, scripts);
                if (!runtime->error().isEmpty()) {
                    answer({}, runtime->error());
                    delete runtime;
                    return;
                }
                runtime->setObjectName(id);
            }
            runtime->call(method, arguments, answer);
        },
        Qt::QueuedConnection);
}

QJsonObject MangayomiExtensions::options(const QString &id) const
{
    return m_installed.value(id).options;
}

void MangayomiExtensions::setOption(const QString &id, const QString &key, const QJsonValue &value)
{
    const auto extension = m_installed.find(id);
    if (extension == m_installed.end() || extension->options.value(key) == value)
        return;
    extension->options.insert(key, value);
    saveSettings(id);
    unload(id); // Many scripts read their settings only when they start.
}

void MangayomiExtensions::readFolder()
{
    const QStringList names = m_folder.entryList({u'*' + QLatin1String(kCodeEnding)}, QDir::Files);
    for (const QString &name : names) {
        const QString id = name.chopped(qsizetype(std::size(kCodeEnding)) - 1);
        const QJsonObject info = QJsonDocument::fromJson(readFile(path(id, kInfoEnding))).object();
        Installed extension{.info = readEntry(info, {}), .code = readFile(path(id, kCodeEnding)), .options = {}, .stored = {}};
        if (extension.info.name.isEmpty() || extension.code.isEmpty()) {
            qCWarning(lcExtensions) << "Skipping a damaged extension:" << name;
            continue;
        }
        extension.info.id = id;
        const QJsonObject settings = QJsonDocument::fromJson(readFile(path(id, kSettingsEnding))).object();
        extension.options = settings.value(u"options").toObject();
        extension.stored = settings.value(u"stored").toObject();
        m_installed.insert(id, extension);
    }
}

void MangayomiExtensions::download(const QUrl &address, qint64 largest, Downloaded done)
{
    if (address.isLocalFile()) {
        QFile file(address.toLocalFile());
        if (!file.open(QIODevice::ReadOnly))
            return done({}, tr("The file could not be read: %1").arg(QDir::toNativeSeparators(file.fileName())));
        if (file.size() > largest)
            return done({}, tr("The file is too large."));
        const QByteArray data = file.readAll();
        return done(data, data.isEmpty() ? tr("The file is empty.") : QString());
    }
    if (!isSafe(address))
        return done({}, tr("The address has to start with https://"));
    QNetworkRequest request(address);
    request.setTransferTimeout(20s);
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("TempestPlayer/%1").arg(QCoreApplication::applicationVersion()));
    QNetworkReply *reply = m_network->get(request);
    connect(reply, &QNetworkReply::downloadProgress, this, [reply, largest](qint64 received) {
        if (received > largest)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [reply, done = std::move(done)] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError)
            return done({}, tr("The download failed: %1").arg(reply->errorString()));
        const QByteArray data = reply->readAll();
        done(data, data.isEmpty() ? tr("The download is empty.") : QString());
    });
}

bool MangayomiExtensions::save(const Installed &extension) const
{
    QJsonObject entry = extension.info.entry;
    entry.insert(QStringLiteral("sourceCodeUrl"), extension.info.code.toString()); // May have been relative.
    return m_folder.mkpath(QStringLiteral(".")) && writeFile(path(extension.info.id, kInfoEnding), QJsonDocument(entry).toJson())
        && writeFile(path(extension.info.id, kCodeEnding), extension.code);
}

void MangayomiExtensions::saveSettings(const QString &id) const
{
    const Installed extension = m_installed.value(id);
    const QJsonObject settings{{QStringLiteral("options"), extension.options}, {QStringLiteral("stored"), extension.stored}};
    if (!writeFile(path(id, kSettingsEnding), QJsonDocument(settings).toJson()))
        qCWarning(lcExtensions) << "Could not save the settings of" << extension.info.name;
}

void MangayomiExtensions::unload(const QString &id)
{
    QMetaObject::invokeMethod(
        m_scripts, [scripts = m_scripts, id] { delete scripts->findChild<ScriptRuntime *>(id, Qt::FindDirectChildrenOnly); },
        Qt::QueuedConnection);
}

QString MangayomiExtensions::path(const QString &id, const char *ending) const
{
    return m_folder.filePath(id + QLatin1String(ending));
}

} // namespace tempest
