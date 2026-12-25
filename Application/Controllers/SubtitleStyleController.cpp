#include "Controllers/SubtitleStyleController.h"

#include <QMetaProperty>
#include <QRegularExpression>

#include <algorithm>

namespace tempest {
namespace {

template<typename Function>
void forEachStored(const QObject &object, Function function)
{
    const QMetaObject *meta = object.metaObject();
    for (int i = meta->propertyOffset(); i < meta->propertyCount(); ++i) {
        const QMetaProperty property = meta->property(i);
        if (property.isWritable())
            function(property, QStringLiteral("subtitles.") + QLatin1String(property.name()));
    }
}

bool isColor(const QString &text)
{
    static const QRegularExpression pattern(QStringLiteral("\\A#[0-9A-Fa-f]{6}\\z"));
    return pattern.match(text).hasMatch();
}

} // namespace

SubtitleStyleController::SubtitleStyleController(IPlaybackEngine &engine, ISettingsStore &settings,
                                                 const QVariantList &fonts, QObject *parent)
    : QObject(parent), m_engine(engine), m_settings(settings), m_fonts(fonts)
{
    if (!fonts.isEmpty())
        m_default.font = fonts.constFirst().toMap().value(QStringLiteral("value")).toString();
    take(m_default);
    load();
    m_engine.setSubtitleStyle(style());
    connect(this, &SubtitleStyleController::changed, this, &SubtitleStyleController::apply);
}

void SubtitleStyleController::reset()
{
    if (isDefault())
        return;
    take(m_default);
    emit changed();
}

SubtitleStyle SubtitleStyleController::style() const
{
    return {m_font, m_size, m_bold, m_color, m_opacity, m_outline, m_outlineColor, m_shadow,
            m_backgroundColor, m_backgroundOpacity, m_raised, m_always};
}

void SubtitleStyleController::take(const SubtitleStyle &style)
{
    m_font = style.font;
    m_size = style.size;
    m_bold = style.bold;
    m_color = style.color;
    m_opacity = style.opacity;
    m_outline = style.outline;
    m_outlineColor = style.outlineColor;
    m_shadow = style.shadow;
    m_backgroundColor = style.backgroundColor;
    m_backgroundOpacity = style.backgroundOpacity;
    m_raised = style.raised;
    m_always = style.always;
}

void SubtitleStyleController::load()
{
    forEachStored(*this, [this](const QMetaProperty &property, const QString &key) {
        const QJsonValue stored = m_settings.value(key);
        QVariant value = stored.toVariant(); // Whole numbers come as such.
        if (!stored.isNull() && !stored.isUndefined() && value.convert(property.metaType()))
            property.write(this, value);
    });
    // The file may hold anything.
    const bool isKnown = std::any_of(m_fonts.begin(), m_fonts.end(), [this](const QVariant &font) {
        return font.toMap().value(QStringLiteral("value")).toString() == m_font;
    });
    if (!isKnown)
        m_font = m_default.font;
    for (auto [color, usual] : {std::pair{&m_color, &m_default.color}, {&m_outlineColor, &m_default.outlineColor},
                                {&m_backgroundColor, &m_default.backgroundColor}}) {
        if (!isColor(*color))
            *color = *usual;
    }
    m_size = std::clamp(m_size, 0.5, 2.0);
    m_opacity = std::clamp(m_opacity, 0.1, 1.0);
    m_outline = std::clamp(m_outline, 0.0, 8.0);
    m_shadow = std::clamp(m_shadow, 0.0, 8.0);
    m_backgroundOpacity = std::clamp(m_backgroundOpacity, 0.0, 1.0);
    m_raised = std::clamp(m_raised, 0.0, 0.9);
}

void SubtitleStyleController::apply()
{
    forEachStored(*this, [this](const QMetaProperty &property, const QString &key) {
        m_settings.setValue(key, QJsonValue::fromVariant(property.read(this)));
    });
    m_engine.setSubtitleStyle(style());
}

} // namespace tempest
