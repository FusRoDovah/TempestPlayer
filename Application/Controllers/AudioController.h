#pragma once

#include "Playback/IPlaybackEngine.h"
#include "Settings/ISettingsStore.h"

#include <QObject>
#include <QVariantList>

namespace tempest {

/// Where the sound goes and how it is coloured: output device and equalizer.
/// Remembers both.
class AudioController : public QObject {
    Q_OBJECT
    /// Choices as objects with a text and a value.
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    /// Empty for the system's default.
    Q_PROPERTY(QString device READ device WRITE setDevice NOTIFY deviceChanged)
    Q_PROPERTY(QVariantList profiles READ profiles CONSTANT)
    Q_PROPERTY(QString profile READ profile WRITE setProfile NOTIFY equalizerChanged)
    Q_PROPERTY(QVariantList frequencies READ frequencies CONSTANT)
    /// One value in dB per frequency.
    Q_PROPERTY(QVariantList gains READ gains NOTIFY equalizerChanged)
    Q_PROPERTY(double gainLimit READ gainLimit CONSTANT)

public:
    /// Both objects must outlive the controller.
    AudioController(IPlaybackEngine &engine, ISettingsStore &settings, QObject *parent = nullptr);

    QVariantList devices() const;
    QString device() const { return m_device.id; }
    QVariantList profiles() const;
    QString profile() const { return m_profile; }
    QVariantList frequencies() const;
    QVariantList gains() const;
    double gainLimit() const { return kEqualizerLimitDb; }

    void setDevice(const QString &id);
    void setProfile(const QString &profile);
    /// Switches to the custom profile, starting from what is heard now.
    Q_INVOKABLE void setGain(int band, double gain);

signals:
    void devicesChanged();
    void deviceChanged();
    void equalizerChanged();

private:
    bool isConnected(const QString &id) const;
    void applyDevice();
    void applyEqualizer();

    IPlaybackEngine &m_engine;
    ISettingsStore &m_settings;
    AudioDevice m_device; ///< The user's choice, even while it is unplugged.
    QString m_usedDevice;
    QString m_profile;
    EqualizerGains m_custom{};
    EqualizerGains m_gains{};
};

} // namespace tempest
