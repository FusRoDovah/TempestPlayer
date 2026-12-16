#pragma once

#include "Controllers/PlaybackController.h"

#include <QtQmlIntegration/qqmlintegration.h>

/// Makes the controller's type known to QML without tying it to QML.
struct PlaybackControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::PlaybackController)
    QML_NAMED_ELEMENT(PlaybackController)
    QML_UNCREATABLE("Provided by the application")
};
