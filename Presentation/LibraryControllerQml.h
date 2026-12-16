#pragma once

#include "Controllers/LibraryController.h"

#include <QtQmlIntegration/qqmlintegration.h>

struct LibraryControllerQml {
    Q_GADGET
    QML_FOREIGN(tempest::LibraryController)
    QML_NAMED_ELEMENT(LibraryController)
    QML_UNCREATABLE("Provided by the application")
};
