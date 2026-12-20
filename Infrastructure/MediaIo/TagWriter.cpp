#include "TagWriter.h"

#include "Library/ArtistNames.h"
#include "NativePath.h"
#include "TagReader.h"

#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QScopeGuard>

#include <taglib/fileref.h>
#include <taglib/tpropertymap.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>

namespace tempest {
namespace {

TagLib::String toTagLib(const QString &text)
{
    return TagLib::String(text.toStdWString());
}

void setValues(TagLib::PropertyMap &tags, const char *key, const QStringList &texts)
{
    TagLib::StringList values;
    for (const QString &text : texts) {
        if (!text.isEmpty())
            values.append(toTagLib(text));
    }
    if (values.isEmpty())
        tags.erase(key);
    else
        tags.replace(key, values);
}

/// Keeps the total in "3/12".
void setNumber(TagLib::PropertyMap &tags, const char *key, int number)
{
    const QString old = QString::fromStdWString(tags[key].toString().toWString());
    const QString total = old.contains(u'/') ? old.sliced(old.indexOf(u'/')) : QString();
    setValues(tags, key, {number > 0 ? QString::number(number) + total : QString()});
}

void apply(const TagChanges &changes, TagLib::PropertyMap &tags)
{
    if (changes.title)
        setValues(tags, "TITLE", {*changes.title});
    if (changes.artists) {
        // As beets and TempestDL do it: one text for display, and a list.
        setValues(tags, "ARTIST", {changes.artists->join(QStringLiteral(", "))});
        if (changes.artists->size() > 1 || tags.contains("ARTISTS"))
            setValues(tags, "ARTISTS", *changes.artists);
    }
    if (changes.albumArtist)
        setValues(tags, "ALBUMARTIST", {*changes.albumArtist});
    if (changes.album)
        setValues(tags, "ALBUM", {*changes.album});
    if (changes.genres)
        setValues(tags, "GENRE", *changes.genres);
    if (changes.year)
        setValues(tags, "DATE", {*changes.year > 0 ? QString::number(*changes.year) : QString()});
    if (changes.trackNumber)
        setNumber(tags, "TRACKNUMBER", *changes.trackNumber);
    if (changes.discNumber)
        setNumber(tags, "DISCNUMBER", *changes.discNumber);
}

bool isPng(const QByteArray &data)
{
    return data.startsWith("\x89PNG");
}

/// Replaces the picture that readTags() shows and keeps all others.
bool applyCover(const QByteArray &cover, TagLib::FileRef &file)
{
    TagLib::List<TagLib::VariantMap> pictures = file.complexProperties("PICTURE");
    const auto shown = [&] {
        for (auto it = pictures.begin(); it != pictures.end(); ++it) {
            if (it->value("pictureType").toString() == "Front Cover")
                return it;
        }
        return pictures.begin();
    };
    if (!pictures.isEmpty())
        pictures.erase(shown());
    if (!cover.isEmpty()) {
        TagLib::VariantMap picture;
        picture["data"] = TagLib::ByteVector(cover.constData(), static_cast<unsigned int>(cover.size()));
        picture["pictureType"] = TagLib::String("Front Cover");
        picture["mimeType"] = TagLib::String(isPng(cover) ? "image/png" : "image/jpeg");
        picture["description"] = TagLib::String();
        pictures.prepend(picture);
    }
    return file.setComplexProperties("PICTURE", pictures);
}

/// Whether the file now says what was asked for, and is still the same music.
bool isAsWanted(const QString &path, const TrackMetadata &before, const TagChanges &changes)
{
    const std::optional<TrackMetadata> after = readTags(path);
    if (!after || after->codec != before.codec || after->sampleRate != before.sampleRate
        || after->channels != before.channels
        || std::abs(after->durationMs - before.durationMs) > 100 + before.durationMs / 50)
        return false;
    const auto same = [](const auto &wanted, const auto &found) { return !wanted || *wanted == found; };
    return (!changes.title || changes.title->isEmpty() || *changes.title == after->title)
        && (!changes.artists || separateArtists(*changes.artists) == after->artists)
        && same(changes.albumArtist, after->albumArtist) && same(changes.album, after->album)
        && same(changes.genres, after->genres) && same(changes.year, after->year)
        && same(changes.trackNumber, after->trackNumber) && same(changes.discNumber, after->discNumber)
        && (!changes.cover || changes.cover->isEmpty() || *changes.cover == after->artwork);
}

bool writeToDisk(const std::wstring &path)
{
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    const bool done = FlushFileBuffers(file);
    CloseHandle(file);
    return done;
}

} // namespace

TagWriteResult TagWriter::writeTags(const QString &path, const TagChanges &changes)
{
    if (changes == TagChanges{})
        return TagWriteResult::Saved;
    const std::optional<TrackMetadata> before = readTags(path);
    if (!before)
        return TagWriteResult::Unreadable;

    const std::wstring original = nativePath(path);
    const DWORD attributes = GetFileAttributesW(original.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES)
        return TagWriteResult::Unreadable;
    if (attributes & FILE_ATTRIBUTE_READONLY)
        return TagWriteResult::Blocked;

    // TagLib goes by the suffix. The library does not look at hidden files.
    const QFileInfo info(path);
    const QString copyPath = info.absolutePath() + QStringLiteral("/~tempest-") + info.fileName().right(100);
    const std::wstring copy = nativePath(copyPath);
    SetFileAttributesW(copy.c_str(), FILE_ATTRIBUTE_NORMAL); // Left over from a crash.
    const auto removeCopy = qScopeGuard([&] {
        // If the original is gone, the copy is the only one left.
        if (GetFileAttributesW(original.c_str()) != INVALID_FILE_ATTRIBUTES)
            DeleteFileW(copy.c_str());
    });
    if (!CopyFileW(original.c_str(), copy.c_str(), FALSE))
        return GetLastError() == ERROR_ACCESS_DENIED ? TagWriteResult::Blocked : TagWriteResult::Failed;
    SetFileAttributesW(copy.c_str(), FILE_ATTRIBUTE_HIDDEN);

    {
        TagLib::FileRef file(copy.c_str(), false);
        if (file.isNull() || !file.file()->isValid())
            return TagWriteResult::Unreadable;
        TagLib::PropertyMap tags = file.properties();
        apply(changes, tags);
        file.setProperties(tags);
        if (changes.cover && !applyCover(*changes.cover, file) && !changes.cover->isEmpty())
            return TagWriteResult::Unsupported;
        if (!file.save())
            return TagWriteResult::Failed;
    }
    if (!isAsWanted(copyPath, *before, changes))
        return TagWriteResult::Unsupported;
    if (!writeToDisk(copy))
        return TagWriteResult::Failed;

    // This keeps the original's permissions and creation date, and works while
    // the player has the file open.
    SetFileAttributesW(copy.c_str(), attributes);
    if (ReplaceFileW(original.c_str(), copy.c_str(), nullptr, 0, nullptr, nullptr))
        return TagWriteResult::Saved;
    const DWORD error = GetLastError();
    // Some network drives cannot do that, and in rare cases it stops halfway.
    if (MoveFileExW(copy.c_str(), original.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return TagWriteResult::Saved;
    qWarning("Could not replace a music file (error %lu)", error);
    return TagWriteResult::Blocked;
}

QByteArray TagWriter::prepareCover(const QString &path)
{
    constexpr qint64 largestFile = 50 * 1024 * 1024;
    constexpr qsizetype largestCover = 5 * 1024 * 1024; // It goes into every track.
    constexpr int largestSide = 2000;
    QFile file(path);
    if (file.size() > largestFile || !file.open(QIODevice::ReadOnly))
        return {};
    const QByteArray data = file.readAll();
    QBuffer buffer;
    buffer.setData(data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    const QImage picture = reader.read();
    if (picture.isNull())
        return {};
    if ((isPng(data) || data.startsWith("\xFF\xD8")) && data.size() <= largestCover)
        return data;

    // Other players may not know the format, or the size would be a burden.
    QImage smaller = picture;
    if (std::max(picture.width(), picture.height()) > largestSide)
        smaller = picture.scaled(largestSide, largestSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QByteArray result;
    QBuffer output(&result);
    output.open(QIODevice::WriteOnly);
    return smaller.save(&output, "JPEG", 92) ? result : QByteArray();
}

} // namespace tempest
