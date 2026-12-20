#pragma once

#include "Extensions/IExtensionHost.h"

#include <QMap>
#include <QStringList>

namespace tempest {

/// Answers from a table. Calls wait for flush(), like real ones take time.
class FakeExtensionHost final : public IExtensionHost {
public:
    static ExtensionInfo extension(const QString &id, const QString &version = QStringLiteral("1.0"))
    {
        return {.id = id,
                .name = QStringLiteral("Extension ") + id,
                .language = QStringLiteral("en"),
                .version = version,
                .website = QStringLiteral("https://a.example"),
                .code = QUrl(QStringLiteral("https://a.example/a.js"))};
    }

    QList<ExtensionInfo> installed() const override { return have.values(); }
    void fetchIndex(const QUrl &repository, IndexDone done) override
    {
        const bool known = indexes.contains(repository);
        done(indexes.value(repository), known ? QString() : QStringLiteral("Not found"));
    }
    void install(const ExtensionInfo &extension, InstallDone done) override
    {
        have.insert(extension.id, extension);
        done({});
    }
    QString saveOwn(const ExtensionInfo &extension, const QString &script) override
    {
        have.insert(extension.id, extension);
        scripts.insert(extension.id, script);
        return {};
    }
    QString script(const QString &id) const override { return scripts.value(id); }
    void remove(const QString &id) override { have.remove(id); }
    void call(const QString &, const QString &method, const QJsonArray &arguments, CallDone done) override
    {
        calls.append(method);
        lastArguments = arguments;
        const bool known = answers.contains(method);
        waiting.append([done, answer = answers.value(method), known] { done(answer, known ? QString() : QStringLiteral("not implemented")); });
    }
    QJsonObject options(const QString &) const override { return chosen; }
    void setOption(const QString &, const QString &key, const QJsonValue &value) override { chosen.insert(key, value); }

    void flush()
    {
        while (!waiting.isEmpty())
            waiting.takeFirst()();
    }

    QMap<QString, ExtensionInfo> have;
    QMap<QString, QString> scripts;
    QMap<QUrl, ExtensionIndex> indexes;
    QMap<QString, QJsonValue> answers;
    QJsonObject chosen;
    QStringList calls;
    QJsonArray lastArguments;
    QList<std::function<void()>> waiting;
};

} // namespace tempest
