#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QUrl>

#include <functional>
#include <optional>

namespace tempest {

/// The user's watch list at a service such as AniList.
class IAnimeAccount : public QObject {
    Q_OBJECT

public:
    enum class Status { Watching, Planned, Paused, Dropped, Completed, Rewatching };
    /// What the list says about one anime.
    struct Entry {
        Status status = Status::Watching;
        int progress = 0; ///< Episodes watched.
    };
    struct List {
        QString userName;
        QHash<int, Entry> entries; ///< By the number of the anime.
    };
    struct Change {
        std::optional<Status> status;
        std::optional<int> progress;
    };
    /// Nothing if it did not work; problem() says why.
    using ListDone = std::function<void(const std::optional<List> &list)>;
    using SaveDone = std::function<void(const std::optional<Entry> &entry)>;

    using QObject::QObject;

    /// Whether the user has to enter the ID that identifies this application
    /// to the service.
    virtual bool needsClientId() const = 0;
    virtual QString clientId() const = 0;
    virtual void setClientId(const QString &clientId) = 0;
    virtual bool isSignedIn() const = 0;
    virtual bool isSigningIn() const = 0;
    virtual void signIn() = 0;
    virtual void cancelSignIn() = 0;
    virtual void signOut() = 0;

    virtual void loadList(ListDone done) = 0;
    /// Adds the anime to the list if it is not there.
    virtual void save(int id, const Change &change, SaveDone done) = 0;

signals:
    void browserRequested(const QUrl &url);
    void sessionChanged();
    void signingInChanged();
    /// For the user.
    void problem(const QString &text);
};

} // namespace tempest
