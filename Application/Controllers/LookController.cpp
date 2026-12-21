#include "LookController.h"

namespace tempest {

namespace {

const QString kTempestKey = QStringLiteral("look.tempest");
const QString kArtKey = QStringLiteral("look.art");

QString text(quint32 argb)
{
    return QStringLiteral("#%1").arg(argb, 8, 16, QLatin1Char('0')).toUpper();
}

/// share of a over b, by channel; the alpha of b.
quint32 mix(quint32 a, quint32 b, double share)
{
    quint32 out = b & 0xFF000000;
    for (int shift : {16, 8, 0}) {
        const double x = (a >> shift) & 0xFF, y = (b >> shift) & 0xFF;
        out |= quint32(qRound(x * share + y * (1 - share))) << shift;
    }
    return out;
}

quint32 alpha(quint32 argb, quint32 value)
{
    return (value << 24) | (argb & 0x00FFFFFF);
}

} // namespace

LookController::LookController(IThemeSource &source, ISettingsStore &settings, QObject *parent)
    : QObject(parent), m_source(source), m_settings(settings), m_tempest(settings.value(kTempestKey, false).toBool()),
      m_art(settings.value(kArtKey, true).toBool())
{
    connect(&m_source, &IThemeSource::changed, this, &LookController::reload);
    reload();
}

void LookController::setTempest(bool tempest)
{
    if (tempest == m_tempest)
        return;
    m_tempest = tempest;
    m_settings.setValue(kTempestKey, tempest);
    emit changed();
}

void LookController::setArt(bool art)
{
    if (art == m_art)
        return;
    m_art = art;
    m_settings.setValue(kArtKey, art);
    emit changed();
}

QVariantList LookController::motifParts() const
{
    QVariantList list;
    for (const MotifPart &part : m_theme.motif)
        list.append(QVariantMap{
            {QStringLiteral("x"), part.box.x()}, {QStringLiteral("y"), part.box.y()},
            {QStringLiteral("width"), part.box.width()}, {QStringLiteral("height"), part.box.height()},
            {QStringLiteral("originX"), part.origin.x()}, {QStringLiteral("originY"), part.origin.y()},
            {QStringLiteral("unit"), part.unit}, {QStringLiteral("animations"), part.animations},
        });
    return list;
}

QVariantMap LookController::playerColors(const TempestTheme &theme)
{
    const auto c = [&theme](const char *name) { return theme.colors.value(QString::fromLatin1(name), 0xFF000000); };
    return {
        {QStringLiteral("background"), text(c("background"))},
        {QStringLiteral("surfaceLowest"), text(c("surfaceLowest"))},
        {QStringLiteral("surface"), text(c("surface"))},
        {QStringLiteral("surfaceHigh"), text(c("surfaceHigh"))},
        {QStringLiteral("outline"), text(c("outline"))},
        {QStringLiteral("outlineVariant"), text(c("border"))},
        {QStringLiteral("text"), text(c("onSurface"))},
        {QStringLiteral("textMuted"), text(c("onSurfaceVariant"))},
        {QStringLiteral("accent"), text(c("primary"))},
        {QStringLiteral("textOnAccent"), text(c("onPrimary"))},
        {QStringLiteral("selected"), text(mix(c("primary"), c("surface"), 0.26))},
        {QStringLiteral("textOnSelected"), text(c("onSurface"))},
        {QStringLiteral("success"), text(c("success"))},
        {QStringLiteral("warning"), text(c("warning"))},
        {QStringLiteral("danger"), text(c("danger"))},
        {QStringLiteral("dangerSurface"), text(alpha(c("danger"), 0x3D))},
        {QStringLiteral("dangerOutline"), text(alpha(c("danger"), 0x80))},
        {QStringLiteral("errorContainer"), text(c("danger"))},
        {QStringLiteral("textOnError"), text(c("onDanger"))},
    };
}

QVariantList LookController::themes() const
{
    QVariantList list;
    for (const TempestTheme &theme : m_source.themes())
        list.append(QVariantMap{{QStringLiteral("id"), theme.id}, {QStringLiteral("name"), theme.name}});
    return list;
}

QString LookController::globalName() const
{
    const QString id = m_source.globalId();
    for (const TempestTheme &theme : m_source.themes())
        if (theme.id == id)
            return theme.name;
    return id;
}

bool LookController::choose(const QString &id)
{
    return m_source.choose(id); // the source tells about the change
}

void LookController::reload()
{
    m_theme = m_source.current();
    m_colors = playerColors(m_theme);
    ++m_generation;
    emit motifReplaced();
    emit changed();
}

} // namespace tempest
