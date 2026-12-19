#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QUrl>

#include <atomic>
#include <functional>
#include <memory>

class QNetworkAccessManager;
class QNetworkReply;

namespace tempest {

/// Runs one Mangayomi extension in a JavaScript engine of its own. The script
/// can reach websites and its own settings; it has no access to files, other
/// programs or other extensions. Everything happens on the runtime's thread,
/// which a script can keep busy for a limited time.
class ScriptRuntime : public QObject {
    Q_OBJECT

public:
    struct Setup {
        QString name; ///< For the log.
        QByteArray code;
        QJsonObject source;  ///< The repository's entry.
        QJsonObject options; ///< What the user chose.
        QJsonObject stored;  ///< What the script stored itself.
        std::function<void(const QJsonObject &stored)> store;
        /// Ends a running script when it becomes true. Must outlive the runtime.
        const std::atomic_bool *stopping = nullptr;
    };
    using Done = std::function<void(const QJsonValue &result, const QString &error)>;

    explicit ScriptRuntime(Setup setup, QObject *parent = nullptr);
    ~ScriptRuntime() override;

    /// Why the script could not be started, or empty.
    QString error() const { return m_error; }
    void call(const QString &method, const QJsonArray &arguments, Done done);

    /// A computer in the user's own network, or this one. Names are not looked up.
    static bool isPrivateHost(const QString &host);

private:
    friend struct ScriptBridge;
    struct Engine;

    bool mayReach(const QUrl &address) const;
    void finish(int id, const QJsonValue &result, const QString &error);
    void answer(QNetworkReply *reply);
    void runJobs();

    Setup m_setup;
    QString m_error;
    QNetworkAccessManager *m_network;
    std::unique_ptr<Engine> m_engine;
    QHash<int, Done> m_calls;
    int m_lastCall = 0;
};

} // namespace tempest
