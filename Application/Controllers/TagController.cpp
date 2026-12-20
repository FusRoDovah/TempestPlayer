#include "TagController.h"

#include "Services/StoreRunner.h"

#include <QScopeGuard>

#include <algorithm>

namespace tempest {
namespace {

const QString kTitle = QStringLiteral("title");
const QString kArtists = QStringLiteral("artists");
const QString kAlbumArtist = QStringLiteral("albumArtist");
const QString kAlbum = QStringLiteral("album");
const QString kGenres = QStringLiteral("genres");
const QString kYear = QStringLiteral("year");
const QString kTrackNumber = QStringLiteral("trackNumber");
const QString kDiscNumber = QStringLiteral("discNumber");

QString numberText(int number)
{
    return number > 0 ? QString::number(number) : QString();
}

QVariantMap valuesOf(const TrackMetadata &track)
{
    return {
        {kTitle, track.title},
        {kArtists, track.artists.join(QStringLiteral("; "))},
        {kAlbumArtist, track.albumArtist},
        {kAlbum, track.album},
        {kGenres, track.genres.join(QStringLiteral("; "))},
        {kYear, numberText(track.year)},
        {kTrackNumber, numberText(track.trackNumber)},
        {kDiscNumber, numberText(track.discNumber)},
    };
}

QStringList names(const QString &text)
{
    QStringList result;
    for (const QString &part : text.split(u';')) {
        const QString name = part.trimmed();
        if (!name.isEmpty() && !result.contains(name, Qt::CaseInsensitive))
            result.append(name);
    }
    return result;
}

} // namespace

TagController::TagController(Services services, QObject *parent) : QObject(parent), m_services(std::move(services)) {}

void TagController::edit(const QStringList &trackIds)
{
    if (m_saving)
        return;
    const int request = ++m_request;
    m_services.runner.query(
        this,
        [trackIds, &files = m_services.files](IStore &store) {
            QList<Track> tracks;
            for (const TrackItem &item : store.user().tracksById(trackIds)) {
                if (const std::optional<TrackMetadata> found = files.readMetadata(item.path))
                    tracks.append({item.path, valuesOf(*found), files.cacheArtwork(found->artwork)});
            }
            return tracks;
        },
        [this, request](const QList<Track> &tracks) {
            if (request != m_request || m_saving)
                return;
            if (tracks.isEmpty())
                return emit notice(tr("The file could not be read."));
            show(tracks);
            emit loaded();
        });
}

void TagController::show(const QList<Track> &tracks)
{
    m_tracks = tracks;
    m_values = tracks.constFirst().values;
    m_mixed.clear();
    for (auto field = m_values.begin(); field != m_values.end(); ++field) {
        const bool same = std::ranges::all_of(tracks, [&](const Track &track) {
            return track.values.value(field.key()) == tracks.constFirst().values.value(field.key());
        });
        if (!same) {
            m_mixed.append(field.key());
            field.value() = QString();
        }
    }
    const QString key = tracks.constFirst().artworkKey;
    m_coverMixed = !std::ranges::all_of(tracks, [&](const Track &track) { return track.artworkKey == key; });
    m_cover = m_coverMixed || key.isEmpty() ? QUrl() : m_services.artworkUrl(key);
    m_newCover.reset();
    emit changed();
    emit coverChanged();
}

void TagController::chooseCover(const QUrl &picture)
{
    const QByteArray data = m_services.writer.prepareCover(picture.toLocalFile());
    if (data.isEmpty())
        return emit notice(tr("This picture could not be read."));
    m_newCover = data;
    m_cover = picture;
    m_coverMixed = false;
    emit coverChanged();
}

void TagController::removeCover()
{
    m_newCover = QByteArray();
    m_cover.clear();
    m_coverMixed = false;
    emit coverChanged();
}

void TagController::save(const QVariantMap &values)
{
    if (m_saving || m_tracks.isEmpty())
        return;
    TagChanges changes;
    const auto edited = [&](const QString &field) -> std::optional<QString> {
        const auto value = values.constFind(field);
        if (value == values.cend())
            return std::nullopt;
        const QString text = value->toString().trimmed();
        return text == m_values.value(field).toString() ? std::nullopt : std::optional(text);
    };
    const auto editedNames = [&](const QString &field) -> std::optional<QStringList> {
        const std::optional<QString> text = edited(field);
        return text ? std::optional(names(*text)) : std::nullopt;
    };
    const auto editedNumber = [&](const QString &field) -> std::optional<int> {
        const std::optional<QString> text = edited(field);
        return text ? std::optional(std::max(0, text->toInt())) : std::nullopt;
    };
    changes.title = edited(kTitle);
    changes.artists = editedNames(kArtists);
    changes.albumArtist = edited(kAlbumArtist);
    changes.album = edited(kAlbum);
    changes.genres = editedNames(kGenres);
    changes.year = editedNumber(kYear);
    changes.trackNumber = editedNumber(kTrackNumber);
    changes.discNumber = editedNumber(kDiscNumber);
    changes.cover = m_newCover;
    if (changes == TagChanges{})
        return emit finished();

    m_saving = true;
    m_savedCount = 0;
    emit savingChanged();
    QStringList paths;
    for (const Track &track : std::as_const(m_tracks))
        paths.append(track.path);

    // On the thread that also scans, so a scan never sees half-done work.
    StoreRunner &runner = m_services.runner;
    runner.write([this, self = QPointer<QObject>(this), &runner, &writer = m_services.writer, paths, changes](IStore &store) {
        // Only functions passed to post() may use `this`.
        QList<TagWriteResult> failures;
        const auto done = qScopeGuard([&] {
            runner.post(self, [this, tried = int(paths.size()), failures] { finish(tried, failures); });
        });
        for (const QString &path : paths) {
            const TagWriteResult result = writer.writeTags(path, changes);
            if (result != TagWriteResult::Saved) {
                qWarning("Tags not saved (reason %d): %ls", int(result), qUtf16Printable(path));
                failures.append(result);
            }
            runner.post(self, [this] {
                ++m_savedCount;
                emit savingChanged();
            });
            runner.runWaitingWrites(store);
        }
    });
}

void TagController::finish(int tried, const QList<TagWriteResult> &failures)
{
    m_saving = false;
    emit savingChanged();
    emit finished();
    if (failures.isEmpty())
        return emit notice(tried == 1 ? tr("Saved") : tr("%1 files saved").arg(tried));
    QString reason;
    switch (failures.constFirst()) {
    case TagWriteResult::Saved: break;
    case TagWriteResult::Unreadable: reason = tr("The file could not be read."); break;
    case TagWriteResult::Unsupported: reason = tr("This format cannot store everything you entered."); break;
    case TagWriteResult::Blocked: reason = tr("The file is write-protected or in use by another program."); break;
    case TagWriteResult::Failed: reason = tr("The file could not be written. Is the drive full?"); break;
    }
    emit notice(tried == 1 ? tr("Not changed: %1").arg(reason)
                           : tr("%1 of %2 files were not changed: %3").arg(failures.size()).arg(tried).arg(reason));
}

} // namespace tempest
