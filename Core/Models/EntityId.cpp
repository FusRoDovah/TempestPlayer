#include "Models/EntityId.h"

#include <QUuid>

namespace tempest {

EntityId EntityId::create()
{
    return EntityId(QUuid::createUuidV7().toString(QUuid::WithoutBraces));
}

std::optional<EntityId> EntityId::fromString(const QString &text)
{
    const QUuid uuid = QUuid::fromString(text);
    if (uuid.isNull())
        return std::nullopt;
    return EntityId(uuid.toString(QUuid::WithoutBraces));
}

} // namespace tempest
