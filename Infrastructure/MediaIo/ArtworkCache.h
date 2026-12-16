#pragma once

#include <QString>

namespace tempest {

/// Keeps covers as small JPEG files named after the original's content, so the
/// same cover in many tracks is stored once.
class ArtworkCache {
public:
    explicit ArtworkCache(QString folder) : m_folder(std::move(folder)) {}

    /// Returns the key, or an empty string if the picture cannot be used.
    QString store(const QByteArray &data) const;
    QString pathFor(const QString &key) const;

private:
    QString m_folder;
};

} // namespace tempest
