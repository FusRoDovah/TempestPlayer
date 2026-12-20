#pragma once

#include "Playback/IPlaybackEngine.h"
#include "Settings/ISettingsStore.h"

#include <QObject>
#include <QUrl>
#include <QVariantList>

namespace tempest {

class PlaybackController;

/// How a video's picture is shown, single pictures, and screenshots.
class PictureController : public QObject {
    Q_OBJECT
    /// Choices as objects with a text and a value.
    Q_PROPERTY(QVariantList aspects READ aspects CONSTANT)
    Q_PROPERTY(QVariantList crops READ crops CONSTANT)
    /// Values of the choices. They stay for other videos of the same folder.
    Q_PROPERTY(int aspect READ aspect WRITE setAspect NOTIFY shapeChanged)
    Q_PROPERTY(int crop READ crop WRITE setCrop NOTIFY shapeChanged)
    Q_PROPERTY(bool changed READ isChanged NOTIFY shapeChanged)
    Q_PROPERTY(bool withSubtitles READ isWithSubtitles WRITE setWithSubtitles NOTIFY withSubtitlesChanged)

public:
    /// The objects must outlive the controller. Screenshots go to the folder.
    PictureController(IPlaybackEngine &engine, PlaybackController &player, ISettingsStore &settings, QString folder,
                      QObject *parent = nullptr);

    QVariantList aspects() const;
    QVariantList crops() const;
    int aspect() const { return m_aspect; }
    int crop() const { return m_crop; }
    bool isChanged() const { return m_aspect != 0 || m_crop != 0; }
    bool isWithSubtitles() const { return m_withSubtitles; }

    void setAspect(int aspect) { setShape(aspect, m_crop); }
    void setCrop(int crop) { setShape(m_aspect, crop); }
    void setWithSubtitles(bool with);

    /// Switch to the next choice and return its name.
    Q_INVOKABLE QString nextAspect();
    Q_INVOKABLE QString nextCrop();
    Q_INVOKABLE void step(bool forward) { m_engine.stepFrame(forward); }
    Q_INVOKABLE void takeScreenshot();
    /// Creates the folder if there is none yet.
    Q_INVOKABLE QUrl screenshotFolder() const;

signals:
    void shapeChanged();
    void withSubtitlesChanged();
    /// The name is empty if it did not work.
    void screenshotTaken(const QString &name);

private:
    void setShape(int aspect, int crop);

    IPlaybackEngine &m_engine;
    PlaybackController &m_player;
    ISettingsStore &m_settings;
    const QString m_folder;
    QUrl m_place; ///< The folder of the current video.
    int m_aspect = 0;
    int m_crop = 0;
    bool m_withSubtitles = true;
    QStringList m_saving;
};

/// A name for a picture of this video, without a suffix and without anything
/// that Windows does not allow.
QString screenshotName(const QString &title, qint64 positionMs);

} // namespace tempest
