#include "Controllers/PictureController.h"

#include "Controllers/PlaybackController.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

#include <array>

namespace tempest {
namespace {

const QString kSubtitlesKey = QStringLiteral("video.screenshotSubtitles");
constexpr qsizetype kLongestTitle = 120;

struct Ratio {
    const char *name;
    double value;
};
constexpr std::array kRatios{Ratio{"16:9", 16.0 / 9}, Ratio{"4:3", 4.0 / 3}, Ratio{"21:9", 64.0 / 27}, Ratio{"2.39:1", 2.39}};
constexpr int kFill = -1;

double ratioOf(int choice)
{
    return choice > 0 && choice <= int(kRatios.size()) ? kRatios[size_t(choice - 1)].value : 0;
}

QVariantMap choice(const QString &text, int value)
{
    return {{QStringLiteral("text"), text}, {QStringLiteral("value"), value}};
}

void addRatios(QVariantList &choices)
{
    for (size_t i = 0; i < kRatios.size(); ++i)
        choices << choice(QLatin1String(kRatios[i].name), int(i) + 1);
}

QVariantMap following(const QVariantList &choices, int current)
{
    for (qsizetype i = 0; i < choices.size(); ++i) {
        if (choices.at(i).toMap().value(QStringLiteral("value")).toInt() == current)
            return choices.at((i + 1) % choices.size()).toMap();
    }
    return choices.constFirst().toMap();
}

} // namespace

QString screenshotName(const QString &title, qint64 positionMs)
{
    static const QRegularExpression forbidden(QStringLiteral("[\\x00-\\x1f<>:\"/\\\\|?*]+"));
    static const QRegularExpression ends(QStringLiteral("^[ .]+|[ .]+$"));
    QString name = QString(title).replace(forbidden, QStringLiteral(" ")).simplified().left(kLongestTitle);
    if (!name.isEmpty() && name.back().isHighSurrogate())
        name.chop(1);
    name.remove(ends);
    if (name.isEmpty())
        name = QStringLiteral("Video");
    const qint64 seconds = positionMs / 1000;
    return QStringLiteral("%1 %2-%3-%4.%5")
        .arg(name)
        .arg(seconds / 3600, 2, 10, QLatin1Char('0'))
        .arg(seconds / 60 % 60, 2, 10, QLatin1Char('0'))
        .arg(seconds % 60, 2, 10, QLatin1Char('0'))
        .arg(positionMs % 1000, 3, 10, QLatin1Char('0'));
}

PictureController::PictureController(IPlaybackEngine &engine, PlaybackController &player, ISettingsStore &settings, QString folder,
                                     QObject *parent)
    : QObject(parent), m_engine(engine), m_player(player), m_settings(settings), m_folder(std::move(folder)),
      m_withSubtitles(settings.value(kSubtitlesKey, true).toBool())
{
    // What suits one episode suits the others, but not another film.
    connect(&player, &PlaybackController::mediaChanged, this, [this] {
        const QUrl place = m_player.source().adjusted(QUrl::RemoveFilename | QUrl::RemoveQuery);
        if (place == m_place)
            return;
        m_place = place;
        setShape(0, 0);
    });
    connect(&engine, &IPlaybackEngine::screenshotTaken, this, [this](const QString &path, bool saved) {
        m_saving.removeOne(path);
        emit screenshotTaken(saved ? QFileInfo(path).fileName() : QString());
    });
}

QVariantList PictureController::aspects() const
{
    QVariantList choices{choice(tr("Original"), 0)};
    addRatios(choices);
    return choices;
}

QVariantList PictureController::crops() const
{
    QVariantList choices{choice(tr("Off"), 0), choice(tr("Fill"), kFill)};
    addRatios(choices);
    return choices;
}

void PictureController::setShape(int aspect, int crop)
{
    if (aspect == m_aspect && crop == m_crop)
        return;
    m_aspect = aspect;
    m_crop = crop;
    m_engine.setPictureShape({.aspect = ratioOf(aspect), .crop = ratioOf(crop), .fill = crop == kFill});
    emit shapeChanged();
}

void PictureController::setWithSubtitles(bool with)
{
    if (with == m_withSubtitles)
        return;
    m_withSubtitles = with;
    m_settings.setValue(kSubtitlesKey, with);
    emit withSubtitlesChanged();
}

QString PictureController::nextAspect()
{
    const QVariantMap next = following(aspects(), m_aspect);
    setAspect(next.value(QStringLiteral("value")).toInt());
    return next.value(QStringLiteral("text")).toString();
}

QString PictureController::nextCrop()
{
    const QVariantMap next = following(crops(), m_crop);
    setCrop(next.value(QStringLiteral("value")).toInt());
    return next.value(QStringLiteral("text")).toString();
}

void PictureController::takeScreenshot()
{
    QDir().mkpath(m_folder);
    const QString name = screenshotName(m_player.title(), m_player.position());
    QString path;
    int number = 1;
    do {
        path = QDir(m_folder).filePath(name + (number > 1 ? QStringLiteral(" (%1)").arg(number) : QString()) + QStringLiteral(".png"));
        ++number;
    } while (QFileInfo::exists(path) || m_saving.contains(path));
    m_saving.append(path);
    m_engine.takeScreenshot(path, m_withSubtitles);
}

QUrl PictureController::screenshotFolder() const
{
    QDir().mkpath(m_folder);
    return QUrl::fromLocalFile(m_folder);
}

} // namespace tempest
