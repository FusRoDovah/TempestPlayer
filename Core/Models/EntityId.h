#pragma once

#include <QHashFunctions>
#include <QString>

#include <optional>

namespace tempest {

/// Stable identity of a library object. It never depends on a file path or on
/// an ID from an external service.
class EntityId {
public:
    /// Creates a new ID. IDs are UUIDv7, so they sort roughly by creation time.
    static EntityId create();

    /// Returns nothing if the text is not a valid, non-null UUID.
    static std::optional<EntityId> fromString(const QString &text);

    /// Lower-case UUID without braces, as stored in the database.
    const QString &toString() const { return m_value; }

    friend bool operator==(const EntityId &, const EntityId &) = default;
    friend size_t qHash(const EntityId &id, size_t seed = 0) { return ::qHash(id.m_value, seed); }

private:
    explicit EntityId(QString value) : m_value(std::move(value)) {}
    QString m_value;
};

} // namespace tempest
