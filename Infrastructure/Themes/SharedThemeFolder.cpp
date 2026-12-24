#include "SharedThemeFolder.h"

#include "MotifArt.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>

namespace tempest {

namespace {

const QString kDefault = QStringLiteral("default");
const QStringList kModes{QStringLiteral("global-with-overrides"), QStringLiteral("global"), QStringLiteral("individual")};
const QRegularExpression kId(QStringLiteral("^[a-z0-9][a-z0-9-]{0,63}$"));
const QRegularExpression kHex(QStringLiteral("^#([0-9A-Fa-f]{6}|[0-9A-Fa-f]{8})$"));
constexpr qint64 kLargest = 256 * 1024;

QJsonObject readObject(const QString &file)
{
    QFile in(file);
    if (in.size() > kLargest || !in.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(in.readAll()).object();
}

/// "#RRGGBB" or "#RRGGBBAA" (the theme format) as 0xAARRGGBB.
std::optional<quint32> argb(const QJsonValue &value)
{
    const QString text = value.toString();
    if (!kHex.match(text).hasMatch())
        return std::nullopt;
    bool ok = false;
    const quint32 rgb = text.mid(1, 6).toUInt(&ok, 16);
    const quint32 alpha = text.size() == 9 ? text.mid(7, 2).toUInt(&ok, 16) : 0xFF;
    return (alpha << 24) | rgb;
}

int semver(const QString &version)
{
    const QStringList parts = version.split(QLatin1Char('.'));
    if (parts.size() != 3)
        return 0;
    return parts[0].toInt() * 1'000'000 + parts[1].toInt() * 1'000 + parts[2].toInt();
}

bool copyFolder(const QString &from, const QString &to)
{
    QDir().mkpath(to);
    for (const QFileInfo &file : QDir(from).entryInfoList(QDir::Files)) {
        const QString target = QDir(to).filePath(file.fileName());
        QFile::remove(target);
        if (!QFile::copy(file.filePath(), target))
            return false;
        QFile::setPermissions(target, QFile::ReadOwner | QFile::WriteOwner | QFile::ReadUser | QFile::WriteUser);
    }
    return true;
}

} // namespace

SharedThemeFolder::SharedThemeFolder(const QString &appId, const QString &root, const QString &bundled, QObject *parent)
    : IThemeSource(parent), m_app(appId), m_root(root), m_bundled(bundled)
{
    const QJsonArray fonts = readObject(QDir(bundled).filePath(QStringLiteral("fonts/fonts.json"))).value(QStringLiteral("fonts")).toArray();
    for (const QJsonValue &font : fonts)
        m_families.insert(font[QStringLiteral("id")].toString(), font[QStringLiteral("family")].toString());
    const QJsonObject colors = readObject(QDir(bundled).filePath(QStringLiteral("themes/default/theme.json"))).value(QStringLiteral("colors")).toObject();
    for (auto it = colors.begin(); it != colors.end(); ++it)
        if (const auto value = argb(it.value()))
            m_defaults.insert(it.key(), *value);
    m_settle.setSingleShot(true);
    m_settle.setInterval(250); // a write is a few file events
    connect(&m_settle, &QTimer::timeout, this, [this] {
        rewatch();
        emit changed();
    });
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_settle, qOverload<>(&QTimer::start));
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_settle, qOverload<>(&QTimer::start));
}

QString SharedThemeFolder::defaultRoot()
{
    const QString chosen = qEnvironmentVariable("TEMPEST_DIR");
    if (!chosen.isEmpty())
        return chosen;
    const QString roaming = qEnvironmentVariable("APPDATA");
    return QDir(roaming.isEmpty() ? QDir::homePath() : roaming).filePath(QStringLiteral("Tempest"));
}

void SharedThemeFolder::loadFonts()
{
    const QJsonArray fonts = readObject(QDir(m_bundled).filePath(QStringLiteral("fonts/fonts.json"))).value(QStringLiteral("fonts")).toArray();
    for (const QJsonValue &font : fonts) {
        const QString folder = QDir(m_bundled).filePath(QStringLiteral("fonts/") + font[QStringLiteral("id")].toString());
        for (const QJsonValue &file : font[QStringLiteral("files")].toArray())
            if (QFontDatabase::addApplicationFont(QDir(folder).filePath(file[QStringLiteral("file")].toString())) < 0)
                qWarning("A theme font could not be loaded");
    }
}

QJsonObject SharedThemeFolder::config() const
{
    return readObject(QDir(m_root).filePath(QStringLiteral("theme-config.json")));
}

QString SharedThemeFolder::mode() const
{
    const QString found = config().value(QStringLiteral("mode")).toString();
    return kModes.contains(found) ? found : kModes.first();
}

QString SharedThemeFolder::globalId() const
{
    const QString found = config().value(QStringLiteral("global")).toString();
    return kId.match(found).hasMatch() ? found : kDefault;
}

QString SharedThemeFolder::own() const
{
    const QJsonObject cfg = config();
    const QJsonObject entry = cfg.value(QStringLiteral("apps")).toObject().value(m_app).toObject();
    const QString theme = entry.value(QStringLiteral("theme")).toString();
    if (!kId.match(theme).hasMatch())
        return {};
    const bool individual = cfg.value(QStringLiteral("mode")).toString() == QStringLiteral("individual");
    return entry.value(QStringLiteral("override")).toBool() || individual ? theme : QString();
}

std::optional<TempestTheme> SharedThemeFolder::load(const QString &folder, const QString &id) const
{
    if (!kId.match(id).hasMatch())
        return std::nullopt;
    const QJsonObject data = readObject(QDir(folder).filePath(QStringLiteral("theme.json")));
    if (data.value(QStringLiteral("id")).toString() != id || data.value(QStringLiteral("schemaVersion")).toInt() != 1)
        return std::nullopt;
    TempestTheme theme{.id = id, .name = data.value(QStringLiteral("name")).toString(id).left(80)};
    const QJsonObject colors = data.value(QStringLiteral("colors")).toObject();
    for (auto it = m_defaults.begin(); it != m_defaults.end(); ++it)
        theme.colors.insert(it.key(), argb(colors.value(it.key())).value_or(it.value())); // anything broken: Default's
    const QJsonObject typography = data.value(QStringLiteral("typography")).toObject();
    theme.headingFamily = m_families.value(typography.value(QStringLiteral("heading")).toString());
    theme.bodyFamily = m_families.value(typography.value(QStringLiteral("body")).toString());
    const QJsonObject shape = data.value(QStringLiteral("shape")).toObject();
    theme.roundness = qBound(0, shape.value(QStringLiteral("roundness")).toInt(8), 20);
    theme.borderWidth = qBound(1, shape.value(QStringLiteral("borderWidth")).toInt(1), 2);
    return theme;
}

void SharedThemeFolder::addMotif(TempestTheme &theme, const QString &folder) const
{
    const QJsonObject motif = readObject(QDir(folder).filePath(QStringLiteral("theme.json"))).value(QStringLiteral("motif")).toObject();
    if (motif.value(QStringLiteral("file")).toString() != QStringLiteral("motif.svg"))
        return;
    const double opacity = motif.value(QStringLiteral("opacity")).toDouble(0.65);
    theme.motifOpacity = opacity >= 0 && opacity <= 1 ? opacity : 0.65;
    QFile file(QDir(folder).filePath(QStringLiteral("motif.svg")));
    if (file.size() <= 262144 && file.open(QIODevice::ReadOnly))
        theme.motif = motif::split(file.readAll()); // empty if the art is not allowed
}

TempestTheme SharedThemeFolder::current() const
{
    const QJsonObject cfg = config();
    QString wanted = globalId();
    const QString chosen = own();
    if (!chosen.isEmpty() && mode() != QStringLiteral("global"))
        wanted = chosen;
    else if (mode() == QStringLiteral("individual"))
        wanted = kDefault;
    for (const QString &base : {QDir(m_root).filePath(QStringLiteral("themes")), QDir(m_bundled).filePath(QStringLiteral("themes"))})
        if (auto theme = load(QDir(base).filePath(wanted), wanted)) {
            addMotif(*theme, QDir(base).filePath(wanted));
            return *theme;
        }
    return load(QDir(m_bundled).filePath(QStringLiteral("themes/default")), kDefault).value_or(TempestTheme{.id = kDefault, .name = QStringLiteral("Default"), .colors = m_defaults});
}

QList<TempestTheme> SharedThemeFolder::themes() const
{
    QHash<QString, TempestTheme> found;
    for (const QString &base : {QDir(m_bundled).filePath(QStringLiteral("themes")), QDir(m_root).filePath(QStringLiteral("themes"))})
        for (const QString &id : QDir(base).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
            if (const auto theme = load(QDir(base).filePath(id), id))
                found.insert(id, *theme); // the shared folder's copy wins
    QList<TempestTheme> list = found.values();
    std::sort(list.begin(), list.end(), [](const TempestTheme &a, const TempestTheme &b) {
        if ((a.id == kDefault) != (b.id == kDefault))
            return a.id == kDefault;
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    return list;
}

bool SharedThemeFolder::locked(const std::function<bool()> &work)
{
    if (!QDir().mkpath(m_root))
        return false;
    const QString lock = QDir(m_root).filePath(QStringLiteral(".lock"));
    QFile file(lock);
    const QDateTime deadline = QDateTime::currentDateTimeUtc().addSecs(5);
    while (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        const QFileInfo info(lock);
        if (info.exists() && info.lastModified().secsTo(QDateTime::currentDateTime()) > 30) {
            QFile::remove(lock); // left behind by an app that crashed
            continue;
        }
        if (QDateTime::currentDateTimeUtc() > deadline)
            return false;
        QThread::msleep(50);
    }
    file.write(QByteArray::number(static_cast<qint64>(QCoreApplication::applicationPid())));
    file.close();
    const bool done = work();
    QFile::remove(lock);
    return done;
}

bool SharedThemeFolder::ensure()
{
    // Built-in themes, unless a newer copy or a theme of the user with that id is there.
    const QString themes = QDir(m_root).filePath(QStringLiteral("themes"));
    QDir().mkpath(themes);
    const QString bundled = QDir(m_bundled).filePath(QStringLiteral("themes"));
    for (const QString &id : QDir(bundled).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QJsonObject ours = readObject(QDir(bundled).filePath(id + QStringLiteral("/theme.json")));
        const QString target = QDir(themes).filePath(id);
        if (QFileInfo::exists(target)) {
            const QJsonObject there = readObject(QDir(target).filePath(QStringLiteral("theme.json")));
            if (!there.isEmpty() && !there.value(QStringLiteral("builtIn")).toBool())
                continue;
            if (!there.isEmpty() && semver(there.value(QStringLiteral("version")).toString()) >= semver(ours.value(QStringLiteral("version")).toString()))
                continue;
        }
        const QString temporary = QDir(themes).filePath(QStringLiteral(".tmp-") + id);
        QDir(temporary).removeRecursively();
        if (!copyFolder(QDir(bundled).filePath(id), temporary))
            return false;
        QDir(target).removeRecursively();
        if (!QDir().rename(temporary, target))
            return false;
    }
    if (!QFileInfo::exists(QDir(m_root).filePath(QStringLiteral("theme-config.json"))))
        return writeConfig({{QStringLiteral("configVersion"), 1}, {QStringLiteral("mode"), kModes.first()},
                            {QStringLiteral("global"), kDefault}, {QStringLiteral("apps"), QJsonObject()},
                            {QStringLiteral("recent"), QJsonArray()}, {QStringLiteral("favorites"), QJsonArray()}});
    return true;
}

bool SharedThemeFolder::writeConfig(QJsonObject config)
{
    config.insert(QStringLiteral("updatedAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    config.insert(QStringLiteral("updatedBy"), m_app);
    QSaveFile out(QDir(m_root).filePath(QStringLiteral("theme-config.json")));
    if (!out.open(QIODevice::WriteOnly))
        return false;
    out.write(QJsonDocument(config).toJson(QJsonDocument::Indented));
    return out.commit();
}

bool SharedThemeFolder::choose(const QString &id)
{
    if (!id.isEmpty()) {
        const auto all = themes();
        if (std::none_of(all.begin(), all.end(), [&id](const TempestTheme &theme) { return theme.id == id; }))
            return false;
    }
    const bool done = locked([this, &id] {
        if (!ensure())
            return false;
        QJsonObject cfg = config();
        QJsonObject apps = cfg.value(QStringLiteral("apps")).toObject();
        QJsonObject entry = apps.value(m_app).toObject();
        if (id.isEmpty()) {
            entry.insert(QStringLiteral("override"), false);
        } else {
            entry.insert(QStringLiteral("theme"), id);
            entry.insert(QStringLiteral("override"), true);
            QJsonArray recent{id};
            for (const QJsonValue &seen : cfg.value(QStringLiteral("recent")).toArray())
                if (seen.toString() != id && recent.size() < 20)
                    recent.append(seen);
            cfg.insert(QStringLiteral("recent"), recent);
        }
        apps.insert(m_app, entry);
        cfg.insert(QStringLiteral("apps"), apps);
        return writeConfig(cfg);
    });
    if (done)
        emit changed();
    return done;
}

void SharedThemeFolder::watch()
{
    rewatch();
}

void SharedThemeFolder::rewatch()
{
    // A file that was replaced is no longer watched, and the folder may have been created since.
    const QStringList wanted{m_root, QDir(m_root).filePath(QStringLiteral("theme-config.json")), QDir(m_root).filePath(QStringLiteral("themes"))};
    for (const QString &path : wanted)
        if (QFileInfo::exists(path) && !m_watcher.files().contains(path) && !m_watcher.directories().contains(path))
            m_watcher.addPath(path);
}

} // namespace tempest
