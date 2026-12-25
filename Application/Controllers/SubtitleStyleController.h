#pragma once

#include "Playback/IPlaybackEngine.h"
#include "Settings/ISettingsStore.h"

#include <QObject>
#include <QVariantList>

namespace tempest {

/// How subtitles look; see SubtitleStyle. Every property that can be written
/// is stored under its own name.
class SubtitleStyleController : public QObject {
    Q_OBJECT
    /// Choices as objects with at least a text and a value.
    Q_PROPERTY(QVariantList fonts READ fonts CONSTANT)
    Q_PROPERTY(bool isDefault READ isDefault NOTIFY changed)
    Q_PROPERTY(QString font MEMBER m_font NOTIFY changed)
    Q_PROPERTY(double size MEMBER m_size NOTIFY changed)
    Q_PROPERTY(bool bold MEMBER m_bold NOTIFY changed)
    Q_PROPERTY(QString color MEMBER m_color NOTIFY changed)
    Q_PROPERTY(double opacity MEMBER m_opacity NOTIFY changed)
    Q_PROPERTY(double outline MEMBER m_outline NOTIFY changed)
    Q_PROPERTY(QString outlineColor MEMBER m_outlineColor NOTIFY changed)
    Q_PROPERTY(double shadow MEMBER m_shadow NOTIFY changed)
    Q_PROPERTY(QString backgroundColor MEMBER m_backgroundColor NOTIFY changed)
    Q_PROPERTY(double backgroundOpacity MEMBER m_backgroundOpacity NOTIFY changed)
    Q_PROPERTY(double raised MEMBER m_raised NOTIFY changed)
    Q_PROPERTY(bool always MEMBER m_always NOTIFY changed)

public:
    /// The engine and the settings must outlive the controller. The first font
    /// is the usual one.
    SubtitleStyleController(IPlaybackEngine &engine, ISettingsStore &settings, const QVariantList &fonts,
                            QObject *parent = nullptr);

    QVariantList fonts() const { return m_fonts; }
    bool isDefault() const { return style() == m_default; }
    Q_INVOKABLE void reset();

signals:
    void changed();

private:
    SubtitleStyle style() const;
    void take(const SubtitleStyle &style);
    void load();
    void apply();

    IPlaybackEngine &m_engine;
    ISettingsStore &m_settings;
    const QVariantList m_fonts;
    SubtitleStyle m_default;

    QString m_font;
    double m_size;
    bool m_bold;
    QString m_color;
    double m_opacity;
    double m_outline;
    QString m_outlineColor;
    double m_shadow;
    QString m_backgroundColor;
    double m_backgroundOpacity;
    double m_raised;
    bool m_always;
};

} // namespace tempest
