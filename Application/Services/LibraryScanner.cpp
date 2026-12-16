#include "LibraryScanner.h"

#include <QDateTime>
#include <QDirIterator>
#include <QFileInfo>

#include <algorithm>

namespace tempest {
namespace {

constexpr int kFilesPerTransaction = 50;

const QStringList &musicFilePatterns()
{
    static const QStringList patterns{
        QStringLiteral("*.flac"), QStringLiteral("*.mp3"), QStringLiteral("*.wav"), QStringLiteral("*.m4a"),
        QStringLiteral("*.aac"),  QStringLiteral("*.opus"), QStringLiteral("*.ogg"), QStringLiteral("*.oga"),
    };
    return patterns;
}

FileStamp stampOf(const QFileInfo &file)
{
    return {file.filePath(), file.size(), file.lastModified().toMSecsSinceEpoch()};
}

bool sameStamp(const FileStamp &a, const FileStamp &b)
{
    return a.sizeBytes == b.sizeBytes && a.modifiedMs == b.modifiedMs;
}

/// Whether the file is still where, and as, the library last saw it.
bool isInPlace(const KnownFile &file)
{
    const QFileInfo info(file.stamp.path);
    return !file.missing && info.exists() && sameStamp(stampOf(info), file.stamp);
}

} // namespace

ScanResult LibraryScanner::scan(std::stop_token stop, const Progress &progress,
                                const std::function<void()> &betweenBatches)
{
    ScanResult result;
    m_toImport.clear();
    m_changed.clear();
    m_folderArtwork.clear();

    // Find everything that disappeared before importing, so that a moved file
    // can be recognised no matter which folder is looked at first.
    for (const LibraryFolder &folder : m_store.folders())
        compareFolder(folder, stop, result);

    // Files that changed in place go first. They keep their identity even if an
    // unchanged copy of them has appeared elsewhere.
    std::ranges::stable_partition(m_toImport, [this](const FileStamp &file) { return m_changed.contains(file.path); });

    const int total = static_cast<int>(m_toImport.size());
    for (int start = 0; start < total && !stop.stop_requested(); start += kFilesPerTransaction) {
        m_store.transaction([&] {
            const int end = std::min(start + kFilesPerTransaction, total);
            for (int i = start; i < end && !stop.stop_requested(); ++i) {
                importFile(m_toImport.at(i), result);
                if (progress)
                    progress(i + 1, total);
            }
        });
        if (betweenBatches)
            betweenBatches();
    }
    result.cancelled = stop.stop_requested();
    return result;
}

void LibraryScanner::compareFolder(const LibraryFolder &folder, std::stop_token stop, ScanResult &result)
{
    // An unplugged drive says nothing about its files, so leave them alone.
    const QFileInfo root(folder.path);
    if (!root.isDir() || !root.isReadable()) {
        result.unavailableFolders.append(folder.path);
        return;
    }

    QHash<QString, KnownFile> known;
    for (const KnownFile &file : m_store.filesBelow(folder.path))
        known.insert(file.stamp.path.toCaseFolded(), file);

    QStringList returned;
    QDirIterator files(folder.path, musicFilePatterns(), QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
    while (files.hasNext()) {
        if (stop.stop_requested())
            return;
        const FileStamp found = stampOf(files.nextFileInfo());
        const auto match = known.constFind(found.path.toCaseFolded());
        if (match == known.cend()) {
            m_toImport.append(found);
            continue;
        }
        if (!sameStamp(match->stamp, found)) {
            m_toImport.append(found);
            m_changed.insert(found.path, *match);
        } else if (match->missing) {
            returned.append(match->id);
        }
        known.erase(match);
    }

    m_store.transaction([&] {
        for (const QString &fileId : returned) {
            m_store.setMissing(fileId, false);
            ++result.added;
        }
        for (const KnownFile &file : known) {
            if (!file.missing) {
                m_store.setMissing(file.id, true);
                ++result.removed;
            }
        }
    });
}

void LibraryScanner::importFile(const FileStamp &file, ScanResult &result)
{
    const std::optional<TrackMetadata> metadata = m_files.readMetadata(file.path);
    const QByteArray hash = metadata ? m_files.contentHash(file.path) : QByteArray();
    if (hash.isEmpty()) {
        // Possibly locked or still being written. The old stamp stays, so the
        // next scan tries again.
        result.unreadableFiles.append(file.path);
        return;
    }

    const QList<KnownFile> sameContent = m_store.filesWithContent(file.sizeBytes, hash);
    std::optional<KnownFile> existing = movedFrom(file, sameContent, *metadata);
    if (!existing) {
        const auto copy = std::ranges::find_if(sameContent, [&](const KnownFile &other) {
            return other.stamp.path.compare(file.path, Qt::CaseInsensitive) != 0 && isInPlace(other);
        });
        if (copy != sameContent.cend()) {
            m_store.addCopy(file, hash, *copy);
            ++result.added;
            return;
        }
        // Same place, new content: the same track with edited tags. Unless its
        // record has moved on to another file during this scan.
        const auto changed = m_changed.constFind(file.path);
        if (changed != m_changed.cend())
            existing = *changed;
    }
    for (auto it = m_changed.begin(); existing && it != m_changed.end();)
        it = it->id == existing->id ? m_changed.erase(it) : std::next(it);

    m_store.saveTrack(file, hash, *metadata, artworkFor(file, *metadata), existing);
    ++(existing ? result.updated : result.added);
}

std::optional<KnownFile> LibraryScanner::movedFrom(const FileStamp &file, const QList<KnownFile> &sameContent,
                                                   const TrackMetadata &metadata)
{
    QList<KnownFile> candidates;
    for (const KnownFile &other : sameContent) {
        if (!isInPlace(other))
            candidates.append(other);
    }
    // Only the content changed at a known path; tags need no guessing there.
    if (candidates.isEmpty() && !m_changed.contains(file.path))
        candidates = m_store.missingFilesLike(metadata);
    // With more than one possible origin it would be a guess, so do not merge.
    return candidates.size() == 1 ? std::optional(candidates.constFirst()) : std::nullopt;
}

QString LibraryScanner::artworkFor(const FileStamp &file, const TrackMetadata &metadata)
{
    const QString embedded = m_files.cacheArtwork(metadata.artwork);
    if (!embedded.isEmpty())
        return embedded;
    const QString folder = QFileInfo(file.path).absolutePath();
    auto cached = m_folderArtwork.constFind(folder);
    if (cached == m_folderArtwork.cend())
        cached = m_folderArtwork.insert(folder, m_files.cacheArtwork(m_files.folderArtwork(folder)));
    return *cached;
}

} // namespace tempest
