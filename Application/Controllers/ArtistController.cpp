#include "ArtistController.h"

#include "Services/StoreRunner.h"

namespace tempest {
namespace {

struct Found {
    std::optional<ArtistRef> artist;
    QList<GroupItem> albums;
    QList<TrackItem> tracks;
};

} // namespace

ArtistController::ArtistController(StoreRunner &runner, QObject *parent) : QObject(parent), m_runner(runner) {}

QString ArtistController::artworkKey() const
{
    for (const TrackItem &track : m_tracks.items()) {
        if (!track.artworkKey.isEmpty())
            return track.artworkKey;
    }
    return {};
}

double ArtistController::durationMs() const
{
    qint64 sum = 0;
    for (const TrackItem &track : m_tracks.items())
        sum += track.durationMs;
    return double(sum);
}

void ArtistController::open(const QString &name, bool keepPresent)
{
    if (!name.isEmpty())
        load(name, keepPresent ? Step::Follow : Step::Open);
}

bool ArtistController::back()
{
    if (m_trail.isEmpty())
        return false;
    load(m_trail.takeLast(), Step::Refresh);
    return true;
}

void ArtistController::reload()
{
    if (!m_name.isEmpty())
        load(m_name, Step::Refresh);
}

void ArtistController::load(const QString &name, Step step)
{
    const int request = ++m_request;
    m_runner.query(
        this,
        [name](IStore &store) {
            Found found;
            found.artist = store.library().findArtist(name);
            if (!found.artist)
                return found;
            LibraryFilter byArtist;
            byArtist.artistId = found.artist->id;
            found.albums = store.library().groups(GroupKind::Album, byArtist);
            found.tracks = store.library().tracks({}, GroupRef{GroupKind::Artist, found.artist->id});
            return found;
        },
        [this, request, name, step](const Found &found) {
            if (request != m_request || (step != Step::Refresh && found.tracks.isEmpty()))
                return;
            const QString shown = found.artist ? found.artist->name : name;
            if (step == Step::Open)
                m_trail.clear();
            else if (step == Step::Follow && !m_name.isEmpty() && m_name != shown)
                m_trail.append(m_name);
            m_name = shown;
            m_albums.setItems(found.albums);
            m_tracks.setItems(found.tracks);
            emit changed();
            if (step != Step::Refresh)
                emit opened();
        });
}

void ArtistController::play(int row)
{
    if (row >= -1 && row < m_tracks.items().size() && !m_tracks.items().isEmpty())
        emit playRequested(m_tracks.items(), row);
}

QStringList ArtistController::trackIds() const
{
    QStringList ids;
    for (const TrackItem &track : m_tracks.items())
        ids.append(track.id);
    return ids;
}

} // namespace tempest
