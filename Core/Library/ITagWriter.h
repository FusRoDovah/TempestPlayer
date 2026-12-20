#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <optional>

namespace tempest {

/// What to change in a music file. Fields without a value stay as they are;
/// empty texts and lists, and 0, remove the field.
struct TagChanges {
    std::optional<QString> title;
    std::optional<QStringList> artists;
    std::optional<QString> albumArtist;
    std::optional<QString> album;
    std::optional<QStringList> genres;
    std::optional<int> year;
    std::optional<int> trackNumber;
    std::optional<int> discNumber;
    std::optional<QByteArray> cover; ///< From prepareCover(), or empty.

    bool operator==(const TagChanges &) const = default;
};

enum class TagWriteResult {
    Saved,
    Unreadable,  ///< Damaged, missing or not music.
    Unsupported, ///< The format has no place for one of the fields.
    Blocked,     ///< Write-protected, or in use by another program.
    Failed,      ///< For example because the drive is full.
};

/// Changes the tags inside music files.
class ITagWriter {
public:
    virtual ~ITagWriter() = default;

    /// Changes everything or, on any failure, nothing at all.
    virtual TagWriteResult writeTags(const QString &path, const TagChanges &changes) = 0;
    /// Reads a picture file for use as a cover. Empty if it is none.
    virtual QByteArray prepareCover(const QString &path) = 0;
};

} // namespace tempest
