#pragma once

#include "Library/LibraryTypes.h"

#include <QAbstractListModel>
#include <QHash>
#include <QObject>
#include <QUrl>
#include <QVariantList>

#include <functional>
#include <optional>

namespace tempest {

class SpotifyApi;
class SpotifyAuth;
class SpotifyEngine;

struct SpotifyItem {
    enum Kind { Track, Album, Playlist, Artist };
    Kind kind = Track;
    QString id;
    QString uri;
    QString title;
    QString subtitle; ///< Artists, an owner, or what the item is.
    QString album;
    QString artist;
    QString artworkUrl;
    QString link; ///< The item on Spotify's website.
    qint64 durationMs = 0;
    QString when; ///< For recently played songs.
};

/// Spotify's songs, albums, playlists or artists, as one list.
class SpotifyItemModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Role { KindRole = Qt::UserRole + 1, TitleRole, SubtitleRole, ArtworkRole, DurationRole, UriRole, WhenRole };
    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : int(m_items.size()); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    const QList<SpotifyItem> &items() const { return m_items; }
    void setItems(QList<SpotifyItem> items);

signals:
    void countChanged();

private:
    QList<SpotifyItem> m_items;
};

/// Shows the user's Spotify library and plays from it by remote control.
/// Only Spotify's own lists are shown; nothing is counted here.
class SpotifyController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString clientId READ clientId WRITE setClientId NOTIFY clientIdChanged)
    Q_PROPERTY(bool signedIn READ signedIn NOTIFY sessionChanged)
    Q_PROPERTY(bool signingIn READ signingIn NOTIFY signingInChanged)
    Q_PROPERTY(QString userName READ userName NOTIFY userChanged)
    Q_PROPERTY(Section section READ section WRITE setSection NOTIFY sectionChanged)
    Q_PROPERTY(Range range READ range WRITE setRange NOTIFY rangeChanged)
    Q_PROPERTY(SpotifyItemModel *items READ items CONSTANT)
    /// Spotify's top lists for the range, whatever section is shown.
    Q_PROPERTY(QVariantList topSongs READ topSongs NOTIFY topsChanged)
    Q_PROPERTY(QVariantList topArtists READ topArtists NOTIFY topsChanged)
    Q_PROPERTY(QString heading READ heading NOTIFY viewChanged)
    Q_PROPERTY(QString headingLink READ headingLink NOTIFY viewChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString problem READ problem NOTIFY problemChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(QString deviceId READ deviceId WRITE setDeviceId NOTIFY devicesChanged)

public:
    enum Section { Liked, Albums, Playlists, Artists, Recent, TopTracks, TopArtists };
    Q_ENUM(Section)
    enum Range { Weeks, Months, Years };
    Q_ENUM(Range)

    /// All must outlive the controller.
    SpotifyController(SpotifyAuth &auth, SpotifyApi &api, SpotifyEngine &engine, QObject *parent = nullptr);

    QString clientId() const;
    void setClientId(const QString &clientId);
    bool signedIn() const;
    bool signingIn() const;
    QString userName() const { return m_userName; }
    Section section() const { return m_section; }
    void setSection(Section section);
    Range range() const { return m_range; }
    void setRange(Range range);
    SpotifyItemModel *items() { return &m_items; }
    QString heading() const { return m_stack.isEmpty() ? QString() : m_stack.last().heading; }
    QString headingLink() const { return m_stack.isEmpty() ? QString() : m_stack.last().link; }
    bool loading() const { return m_loading > 0; }
    QString problem() const { return m_problem; }
    QVariantList devices() const { return m_devices; }
    QString deviceId() const { return m_deviceId; }
    void setDeviceId(const QString &deviceId);

    Q_INVOKABLE void signIn();
    Q_INVOKABLE void cancelSignIn();
    Q_INVOKABLE void signOut();
    Q_INVOKABLE void reload();
    /// Plays a song, or opens an album, playlist or artist.
    Q_INVOKABLE void activate(int row);
    Q_INVOKABLE void back();
    Q_INVOKABLE void loadTops();
    Q_INVOKABLE void playTop(int row);
    /// Opens the artist in the Top Artists section.
    Q_INVOKABLE void openTopArtist(int row);
    QVariantList topSongs() const { return listOf(TopTracks); }
    QVariantList topArtists() const { return listOf(TopArtists); }
    Q_INVOKABLE void openInSpotify(int row);
    Q_INVOKABLE void openHeadingInSpotify();
    Q_INVOKABLE void refreshDevices();

    /// The parsing is public for the tests.
    static std::optional<SpotifyItem> trackFrom(const QJsonObject &track, const QString &artworkFallback = {});
    static std::optional<SpotifyItem> itemFrom(SpotifyItem::Kind kind, const QJsonObject &object);

signals:
    void clientIdChanged();
    void sessionChanged();
    void signingInChanged();
    void userChanged();
    void sectionChanged();
    void rangeChanged();
    void viewChanged();
    void loadingChanged();
    void topsChanged();
    void artistOpened();
    void problemChanged();
    void devicesChanged();
    void playRequested(const QList<tempest::TrackItem> &tracks, int index);
    void linkRequested(const QUrl &url);

private:
    struct View {
        QString heading;
        QString link;
        QList<SpotifyItem> items;
    };

    void loadSection();
    /// Answers at once if the list is known already.
    void load(Section section, std::function<void(const QList<SpotifyItem> &)> done);
    void playItems(const QList<SpotifyItem> &items, int row);
    QVariantList listOf(Section section) const;
    void loadUser();
    void openView(const QString &heading, const QString &link, const QString &path, const QString &listKey,
                  const QString &wrapper, const QString &artworkFallback, SpotifyItem::Kind kind = SpotifyItem::Track);
    void fetch(const QString &path, const QString &listKey, int limit, std::function<void(const QJsonArray &)> done);
    void show(const QList<SpotifyItem> &items);
    void setProblem(const QString &text);
    QString sectionKey(Section section) const;

    SpotifyAuth &m_auth;
    SpotifyApi &m_api;
    SpotifyEngine &m_engine;
    SpotifyItemModel m_items;
    QHash<QString, QList<SpotifyItem>> m_cache;
    QList<View> m_stack;
    Section m_section = Liked;
    Range m_range = Months;
    QString m_userName;
    QString m_problem;
    QVariantList m_devices;
    QString m_deviceId;
    int m_loading = 0;
    bool m_topsWanted = false;
    int m_generation = 0; ///< Answers for an older view are dropped.
};

} // namespace tempest

