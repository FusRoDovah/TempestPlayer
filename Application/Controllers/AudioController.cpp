#include "Controllers/AudioController.h"

#include <QJsonArray>

#include <algorithm>
#include <array>

namespace tempest {
namespace {

const QString kDeviceKey = QStringLiteral("audio.device");
const QString kDeviceNameKey = QStringLiteral("audio.deviceName");
const QString kProfileKey = QStringLiteral("audio.equalizerProfile");
const QString kCustomKey = QStringLiteral("audio.equalizerCustom");

const QString kFlat = QStringLiteral("flat");
const QString kCustom = QStringLiteral("custom");

struct Profile {
    const char *id;
    const char *name;
    EqualizerGains gains;
};

// Bands: 31, 62, 125, 250, 500 Hz, 1, 2, 4, 8, 16 kHz.
constexpr std::array kProfiles{
    Profile{"flat", QT_TRANSLATE_NOOP("tempest::AudioController", "Flat"), {}},
    Profile{"clarity", QT_TRANSLATE_NOOP("tempest::AudioController", "Great Sage Clarity"),
            {-2, -1, 0, -1.5, -1, 0, 2, 3.5, 3, 2}},
    Profile{"bass", QT_TRANSLATE_NOOP("tempest::AudioController", "Rimuru Bass"), {6, 5.5, 4, 2, 0, 0, 0, 0, 0.5, 1}},
    Profile{"vocals", QT_TRANSLATE_NOOP("tempest::AudioController", "Vocals"), {-4, -3, -1.5, 0, 2, 3.5, 3.5, 2, 0, -1}},
    Profile{"rock", QT_TRANSLATE_NOOP("tempest::AudioController", "Rock"), {4, 3.5, 2, 0, -1.5, -1, 1, 2.5, 3.5, 3.5}},
};

QVariantMap choice(const QString &text, const QString &value)
{
    return {{QStringLiteral("text"), text}, {QStringLiteral("value"), value}};
}

} // namespace

AudioController::AudioController(IPlaybackEngine &engine, ISettingsStore &settings, QObject *parent)
    : QObject(parent), m_engine(engine), m_settings(settings),
      m_device{settings.value(kDeviceKey).toString(), settings.value(kDeviceNameKey).toString()}
{
    const QJsonArray custom = settings.value(kCustomKey).toArray();
    for (size_t band = 0; band < m_custom.size(); ++band)
        m_custom[band] = std::clamp(custom.at(qsizetype(band)).toDouble(), -kEqualizerLimitDb, kEqualizerLimitDb);
    setProfile(settings.value(kProfileKey).toString(kFlat));

    connect(&engine, &IPlaybackEngine::audioDevicesChanged, this, [this] {
        applyDevice();
        emit devicesChanged();
    });
    applyDevice();
}

bool AudioController::isConnected(const QString &id) const
{
    const QList<AudioDevice> devices = m_engine.audioDevices();
    return std::ranges::find(devices, id, &AudioDevice::id) != devices.cend();
}

/// Uses the default while the chosen output is unplugged and returns to it
/// when it is back.
void AudioController::applyDevice()
{
    const QString usable = isConnected(m_device.id) ? m_device.id : QString();
    if (usable == m_usedDevice)
        return;
    m_usedDevice = usable;
    m_engine.setAudioDevice(usable);
}

QVariantList AudioController::devices() const
{
    QVariantList choices{choice(tr("Windows Default"), {})};
    const QList<AudioDevice> devices = m_engine.audioDevices();
    for (const AudioDevice &device : devices)
        choices << choice(device.name, device.id);
    if (!m_device.id.isEmpty() && !isConnected(m_device.id))
        choices << choice(tr("%1 (not connected)").arg(m_device.name), m_device.id);
    return choices;
}

void AudioController::setDevice(const QString &id)
{
    if (id == m_device.id)
        return;
    const QList<AudioDevice> devices = m_engine.audioDevices();
    const auto chosen = std::ranges::find(devices, id, &AudioDevice::id);
    m_device = chosen == devices.cend() ? AudioDevice{} : *chosen;
    m_settings.setValue(kDeviceKey, m_device.id);
    m_settings.setValue(kDeviceNameKey, m_device.name);
    applyDevice();
    emit deviceChanged();
    emit devicesChanged();
}

QVariantList AudioController::profiles() const
{
    QVariantList choices;
    for (const Profile &profile : kProfiles)
        choices << choice(tr(profile.name), QString::fromLatin1(profile.id));
    choices << choice(tr("Custom"), kCustom);
    return choices;
}

void AudioController::setProfile(const QString &profile)
{
    if (profile == m_profile)
        return;
    const auto preset = std::ranges::find_if(kProfiles, [&](const Profile &p) { return profile == QLatin1String(p.id); });
    if (preset != kProfiles.end()) {
        m_profile = profile;
        m_gains = preset->gains;
    } else if (profile == kCustom) {
        m_profile = profile;
        m_gains = m_custom;
    } else if (m_profile.isEmpty()) {
        m_profile = kFlat; // The settings name one that no longer exists.
    } else {
        return;
    }
    applyEqualizer();
}

void AudioController::setGain(int band, double gain)
{
    if (band < 0 || size_t(band) >= m_gains.size())
        return;
    m_gains[size_t(band)] = std::clamp(gain, -kEqualizerLimitDb, kEqualizerLimitDb);
    m_custom = m_gains;
    m_profile = kCustom;
    QJsonArray custom;
    for (const double value : m_custom)
        custom.append(value);
    m_settings.setValue(kCustomKey, custom);
    applyEqualizer();
}

void AudioController::applyEqualizer()
{
    m_settings.setValue(kProfileKey, m_profile);
    m_engine.setEqualizer(m_gains);
    emit equalizerChanged();
}

QVariantList AudioController::frequencies() const
{
    return QVariantList(kEqualizerFrequencies.begin(), kEqualizerFrequencies.end());
}

QVariantList AudioController::gains() const
{
    return QVariantList(m_gains.begin(), m_gains.end());
}

} // namespace tempest
