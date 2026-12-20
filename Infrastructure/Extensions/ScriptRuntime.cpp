#include "ScriptRuntime.h"

#include "Cipher.h"
#include "HtmlDocument.h"

#include <QElapsedTimer>
#include <QFile>
#include <QHostAddress>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QStringDecoder>
#include <QTimer>

#pragma warning(push)
#pragma warning(disable : 4100 4244 4267)
#include <quickjs.h>
#pragma warning(pop)

#include <chrono>
#include <utility>

using namespace std::chrono_literals;

namespace tempest {
namespace {

Q_LOGGING_CATEGORY(lcScript, "tempest.extensions.script")

constexpr size_t kMemoryLimit = 256 * 1024 * 1024;
constexpr size_t kStackLimit = 512 * 1024; // Threads have 1 MB.
constexpr qint64 kLongestRunMs = 10'000;        // Without waiting for anything.
constexpr auto kLongestCall = 3min;
constexpr auto kRequestTimeout = 30s;
constexpr qint64 kLargestAnswer = 32 * 1024 * 1024;
constexpr qsizetype kLongestLogLine = 2'000;

/// Text as the server declares it, as UTF-8 if it is that, or otherwise with
/// one character per byte, which scripts that read binary data rely on.
QString decoded(const QByteArray &body, const QByteArray &contentType)
{
    static const QRegularExpression charset(QStringLiteral("charset\\s*=\\s*\"?([^\";,\\s]+)"),
                                            QRegularExpression::CaseInsensitiveOption);
    const QString type = QString::fromLatin1(contentType);
    if (const QRegularExpressionMatch match = charset.match(type); match.hasMatch()) {
        QStringDecoder decoder(match.captured(1).toLatin1().constData());
        if (decoder.isValid())
            return decoder(body);
    }
    QStringDecoder utf8(QStringDecoder::Utf8);
    const QString text = utf8(body);
    static const QRegularExpression textual(QStringLiteral("^\\s*text/|json|xml|javascript|mpegurl"),
                                            QRegularExpression::CaseInsensitiveOption);
    return !utf8.hasError() || textual.match(type).hasMatch() ? text : QString::fromLatin1(body);
}

} // namespace

struct ScriptRuntime::Engine {
    struct Request {
        JSValue resolve = JS_UNDEFINED;
        JSValue reject = JS_UNDEFINED;
        QJsonObject asked;
    };

    JSRuntime *runtime = nullptr;
    JSContext *context = nullptr;
    JSClassID nodeClass = 0;
    JSValue call = JS_UNDEFINED;
    JSValue fireTimer = JS_UNDEFINED;
    QHash<QNetworkReply *, Request> requests;
    QElapsedTimer running;
    const std::atomic_bool *stopping = nullptr;

    QString text(JSValueConst value) const
    {
        size_t length = 0;
        const char *data = JS_ToCStringLen(context, &length, value);
        if (!data) {
            JS_FreeValue(context, JS_GetException(context));
            return {};
        }
        const QString result = QString::fromUtf8(data, qsizetype(length));
        JS_FreeCString(context, data);
        return result;
    }
    JSValue value(const QString &text) const
    {
        const QByteArray utf8 = text.toUtf8();
        return JS_NewStringLen(context, utf8.constData(), size_t(utf8.size()));
    }
    JSValue fromJson(const QJsonValue &json) const
    {
        // Wrapped, because a document cannot hold a plain value.
        const QByteArray text = QJsonDocument(QJsonArray{json}).toJson(QJsonDocument::Compact);
        const JSValue list = JS_ParseJSON(context, text.constData(), size_t(text.size()), "<json>");
        const JSValue result = JS_GetPropertyUint32(context, list, 0);
        JS_FreeValue(context, list);
        return result;
    }
    QString takeException() const
    {
        const JSValue exception = JS_GetException(context);
        const QString result = text(exception);
        JS_FreeValue(context, exception);
        return result.isEmpty() ? QStringLiteral("Unknown error") : result;
    }
    JSValue wrap(const HtmlNode &node) const
    {
        if (node.isNull())
            return JS_NULL;
        const JSValue object = JS_NewObjectClass(context, nodeClass);
        if (!JS_IsException(object))
            JS_SetOpaque(object, new HtmlNode(node));
        return object;
    }
    HtmlNode node(JSValueConst value) const
    {
        const auto *node = static_cast<HtmlNode *>(JS_GetOpaque(value, nodeClass));
        return node ? *node : HtmlNode();
    }
    JSValue wrap(const QList<HtmlNode> &list) const
    {
        const JSValue result = JS_NewArray(context);
        for (qsizetype i = 0; i < list.size(); ++i)
            JS_SetPropertyUint32(context, result, uint32_t(i), wrap(list.at(i)));
        return result;
    }
};

/// The functions of "host" in Prelude.js.
struct ScriptBridge {
    using Engine = ScriptRuntime::Engine;
    using Arguments = JSValueConst *;

    template <auto function>
    static JSValue invoke(JSContext *context, JSValueConst, int, JSValueConst *arguments)
    {
        auto &runtime = *static_cast<ScriptRuntime *>(JS_GetContextOpaque(context));
        return function(runtime, *runtime.m_engine, arguments);
    }
    /// Missing arguments arrive as undefined, up to this count.
    template <auto function>
    static void add(JSContext *context, JSValueConst host, const char *name, int count)
    {
        JS_SetPropertyStr(context, host, name, JS_NewCFunction(context, &invoke<function>, name, count));
    }
    static void addAll(JSContext *context, JSValueConst host)
    {
        add<&log>(context, host, "log", 1);
        add<&done>(context, host, "done", 3);
        add<&startTimer>(context, host, "startTimer", 2);
        add<&parse>(context, host, "parse", 1);
        add<&text>(context, host, "text", 1);
        add<&innerHtml>(context, host, "innerHtml", 1);
        add<&outerHtml>(context, host, "outerHtml", 1);
        add<&name>(context, host, "name", 1);
        add<&children>(context, host, "children", 1);
        add<&attribute>(context, host, "attribute", 2);
        add<&relative>(context, host, "relative", 2);
        add<&select>(context, host, "select", 3);
        add<&option>(context, host, "option", 1);
        add<&stored>(context, host, "stored", 1);
        add<&store>(context, host, "store", 2);
        add<&aes>(context, host, "aes", 4);
        add<&aesWithPassword>(context, host, "aesWithPassword", 3);
        add<&request>(context, host, "request", 5);
    }

    static JSValue log(ScriptRuntime &runtime, Engine &js, Arguments values)
    {
        qCInfo(lcScript).noquote() << runtime.m_setup.name + u':' << js.text(values[0]).left(kLongestLogLine);
        return JS_UNDEFINED;
    }

    static JSValue done(ScriptRuntime &runtime, Engine &js, Arguments values)
    {
        int32_t id = 0;
        JS_ToInt32(js.context, &id, values[0]);
        const QByteArray json = '[' + js.text(values[1]).toUtf8() + ']';
        runtime.finish(id, QJsonDocument::fromJson(json).array().at(0), js.text(values[2]));
        return JS_UNDEFINED;
    }

    static JSValue startTimer(ScriptRuntime &runtime, Engine &js, Arguments values)
    {
        int32_t id = 0;
        double delay = 0;
        JS_ToInt32(js.context, &id, values[0]);
        JS_ToFloat64(js.context, &delay, values[1]);
        constexpr double longest = double(std::chrono::milliseconds(kLongestCall).count());
        QTimer::singleShot(std::chrono::milliseconds(qint64(qBound(0.0, delay, longest))), &runtime, [&runtime, id] {
            Engine &engine = *runtime.m_engine;
            JSValue argument = JS_NewInt32(engine.context, id);
            engine.running.start();
            const JSValue result = JS_Call(engine.context, engine.fireTimer, JS_UNDEFINED, 1, &argument);
            if (JS_IsException(result))
                qCWarning(lcScript).noquote() << runtime.m_setup.name + u':' << engine.takeException();
            JS_FreeValue(engine.context, result);
            runtime.runJobs();
        });
        return JS_UNDEFINED;
    }

    static JSValue parse(ScriptRuntime &, Engine &js, Arguments values)
    {
        return js.wrap(HtmlNode::parse(js.text(values[0]).toUtf8()));
    }
    static JSValue text(ScriptRuntime &, Engine &js, Arguments values) { return js.value(js.node(values[0]).text()); }
    static JSValue innerHtml(ScriptRuntime &, Engine &js, Arguments values) { return js.value(js.node(values[0]).innerHtml()); }
    static JSValue outerHtml(ScriptRuntime &, Engine &js, Arguments values) { return js.value(js.node(values[0]).outerHtml()); }
    static JSValue name(ScriptRuntime &, Engine &js, Arguments values) { return js.value(js.node(values[0]).name()); }
    static JSValue children(ScriptRuntime &, Engine &js, Arguments values) { return js.wrap(js.node(values[0]).children()); }
    static JSValue attribute(ScriptRuntime &, Engine &js, Arguments values)
    {
        const std::optional<QString> found = js.node(values[0]).attribute(js.text(values[1]).toLower());
        return found ? js.value(*found) : JS_NULL;
    }
    static JSValue relative(ScriptRuntime &, Engine &js, Arguments values)
    {
        const HtmlNode node = js.node(values[0]);
        const QString kind = js.text(values[1]);
        return js.wrap(kind == u"parent" ? node.parent() : kind == u"next" ? node.next() : node.previous());
    }
    static JSValue select(ScriptRuntime &runtime, Engine &js, Arguments values)
    {
        const QString selector = js.text(values[1]);
        if (!HtmlNode::isSelector(selector)) // Finds nothing, as in Mangayomi.
            qCWarning(lcScript).noquote() << runtime.m_setup.name + QStringLiteral(": unknown selector") << selector;
        return js.wrap(js.node(values[0]).select(selector, JS_ToBool(js.context, values[2]) > 0));
    }

    static JSValue option(ScriptRuntime &runtime, Engine &js, Arguments values)
    {
        const QJsonValue value = runtime.m_setup.options.value(js.text(values[0]));
        return value.isUndefined() ? JS_UNDEFINED : js.fromJson(value);
    }
    static JSValue stored(ScriptRuntime &runtime, Engine &js, Arguments values)
    {
        const QJsonValue value = runtime.m_setup.stored.value(js.text(values[0]));
        return value.isString() ? js.value(value.toString()) : JS_NULL;
    }
    static JSValue store(ScriptRuntime &runtime, Engine &js, Arguments values)
    {
        runtime.m_setup.stored.insert(js.text(values[0]), js.text(values[1]));
        if (runtime.m_setup.store)
            runtime.m_setup.store(runtime.m_setup.stored);
        return JS_UNDEFINED;
    }

    static std::optional<QByteArray> decrypt(const QByteArray &text, const QByteArray &key, const QByteArray &iv)
    {
        const auto data = QByteArray::fromBase64Encoding(text, QByteArray::AbortOnBase64DecodingErrors);
        return data ? cipher::decrypt(*data, key, iv) : std::nullopt;
    }
    static JSValue aes(ScriptRuntime &, Engine &js, Arguments values)
    {
        const QByteArray text = js.text(values[0]).toUtf8();
        const QByteArray iv = js.text(values[1]).toUtf8();
        const QByteArray key = js.text(values[2]).toUtf8();
        const bool encrypting = JS_ToBool(js.context, values[3]) > 0;
        const std::optional<QByteArray> result =
            encrypting ? cipher::encrypt(text, key, iv) : decrypt(text, key, iv);
        if (!result)
            return js.value(js.text(values[0])); // As in Mangayomi: the text unchanged.
        return js.value(QString::fromUtf8(encrypting ? result->toBase64() : *result));
    }
    static JSValue aesWithPassword(ScriptRuntime &, Engine &js, Arguments values)
    {
        const QByteArray text = js.text(values[0]).toUtf8();
        const QByteArray password = js.text(values[1]).toUtf8();
        if (JS_ToBool(js.context, values[2]) > 0)
            return js.value(QString::fromLatin1(cipher::encryptWithPassword(text, password)));
        const std::optional<QByteArray> result = cipher::decryptWithPassword(text, password);
        return result ? js.value(QString::fromUtf8(*result)) : JS_ThrowTypeError(js.context, "decryptAESCryptoJS failed");
    }

    /// request(method, address, headers, body, follow) returns a promise.
    static JSValue request(ScriptRuntime &runtime, Engine &js, Arguments values)
    {
        const QString method = js.text(values[0]);
        const QUrl address(js.text(values[1]).trimmed());
        if (!runtime.mayReach(address)) {
            const QByteArray shown = address.toString(QUrl::RemoveUserInfo | QUrl::RemoveQuery).toUtf8();
            return JS_ThrowTypeError(js.context, "This address is not allowed: %s", shown.constData());
        }

        QNetworkRequest request(address);
        request.setTransferTimeout(kRequestTimeout);
        const bool follow = JS_ToBool(js.context, values[4]) > 0;
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                             follow ? QNetworkRequest::UserVerifiedRedirectPolicy : QNetworkRequest::ManualRedirectPolicy);
        const QJsonObject headers = toJson(js, values[2]).object();
        for (auto header = headers.begin(); header != headers.end(); ++header) {
            // Qt unpacks the answer only if it chose the packing itself.
            if (header.key().compare(u"Accept-Encoding", Qt::CaseInsensitive) != 0)
                request.setRawHeader(header.key().toUtf8(), header.value().toString().toUtf8());
        }
        QByteArray body;
        if (JS_IsArray(values[3])) {
            for (const QJsonValue &byte : toJson(js, values[3]).array())
                body.append(char(byte.toInt()));
        } else if (!JS_IsNull(values[3])) {
            body = js.text(values[3]).toUtf8();
        }

        JSValue settle[2];
        const JSValue promise = JS_NewPromiseCapability(js.context, settle);
        if (JS_IsException(promise))
            return promise;
        QNetworkReply *reply = runtime.m_network->sendCustomRequest(request, method.toLatin1(), body);
        js.requests.insert(reply, {.resolve = settle[0],
                                   .reject = settle[1],
                                   .asked = {{QStringLiteral("method"), method},
                                             {QStringLiteral("url"), address.toString(QUrl::FullyEncoded)},
                                             {QStringLiteral("headers"), headers},
                                             {QStringLiteral("followRedirects"), follow}}});
        QObject::connect(reply, &QNetworkReply::redirected, &runtime, [&runtime, reply](const QUrl &next) {
            if (runtime.mayReach(reply->url().resolved(next)))
                emit reply->redirectAllowed();
            else
                reply->abort();
        });
        QObject::connect(reply, &QNetworkReply::downloadProgress, &runtime, [reply](qint64 received) {
            if (received > kLargestAnswer)
                reply->abort();
        });
        QObject::connect(reply, &QNetworkReply::finished, &runtime, [&runtime, reply] { runtime.answer(reply); });
        return promise;
    }

    static QJsonDocument toJson(Engine &js, JSValueConst value)
    {
        const JSValue json = JS_JSONStringify(js.context, value, JS_UNDEFINED, JS_UNDEFINED);
        const QByteArray text = js.text(json).toUtf8();
        JS_FreeValue(js.context, json);
        return QJsonDocument::fromJson(text);
    }
};

ScriptRuntime::ScriptRuntime(Setup setup, QObject *parent)
    : QObject(parent), m_setup(std::move(setup)), m_network(new QNetworkAccessManager(this)),
      m_engine(std::make_unique<Engine>())
{
    Engine &js = *m_engine;
    js.stopping = m_setup.stopping;
    js.runtime = JS_NewRuntime();
    JS_SetMemoryLimit(js.runtime, kMemoryLimit);
    JS_SetMaxStackSize(js.runtime, kStackLimit);
    JS_SetInterruptHandler(
        js.runtime,
        [](JSRuntime *, void *opaque) -> int {
            const auto &engine = *static_cast<Engine *>(opaque);
            return engine.running.hasExpired(kLongestRunMs) || (engine.stopping && engine.stopping->load());
        },
        &js);
    js.context = JS_NewContext(js.runtime);
    JS_SetContextOpaque(js.context, this);

    JSClassDef nodeClass{};
    nodeClass.class_name = "HtmlNode";
    nodeClass.finalizer = [](JSRuntime *, JSValueConst value) {
        JSClassID id = 0;
        delete static_cast<HtmlNode *>(JS_GetAnyOpaque(value, &id));
    };
    JS_NewClassID(js.runtime, &js.nodeClass);
    JS_NewClass(js.runtime, js.nodeClass, &nodeClass);

    QFile prelude(QStringLiteral(":/tempest/extensions/Prelude.js"));
    const QByteArray preludeCode = prelude.open(QIODevice::ReadOnly) ? prelude.readAll() : QByteArray();
    js.running.start();
    const JSValue start =
        JS_Eval(js.context, preludeCode.constData(), size_t(preludeCode.size()), "Prelude.js", JS_EVAL_TYPE_GLOBAL);
    if (JS_IsException(start)) {
        m_error = js.takeException();
        return;
    }
    JSValue arguments[]{JS_NewObject(js.context), js.fromJson(m_setup.source)};
    ScriptBridge::addAll(js.context, arguments[0]);
    const JSValue functions = JS_Call(js.context, start, JS_UNDEFINED, 2, arguments);
    if (JS_IsException(functions)) {
        m_error = js.takeException();
    } else {
        js.call = JS_GetPropertyUint32(js.context, functions, 0);
        js.fireTimer = JS_GetPropertyUint32(js.context, functions, 1);
    }
    for (const JSValue value : {start, functions, arguments[0], arguments[1]})
        JS_FreeValue(js.context, value);
    if (!m_error.isEmpty())
        return;

    const JSValue loaded = JS_Eval(js.context, m_setup.code.constData(), size_t(m_setup.code.size()), "extension.js",
                                   JS_EVAL_TYPE_GLOBAL);
    if (JS_IsException(loaded))
        m_error = js.takeException();
    JS_FreeValue(js.context, loaded);
    runJobs();
}

ScriptRuntime::~ScriptRuntime()
{
    Engine &js = *m_engine;
    const auto requests = std::exchange(js.requests, {});
    for (auto request = requests.begin(); request != requests.end(); ++request) {
        request.key()->disconnect(this);
        request.key()->abort();
        JS_FreeValue(js.context, request->resolve);
        JS_FreeValue(js.context, request->reject);
    }
    JS_FreeValue(js.context, js.call);
    JS_FreeValue(js.context, js.fireTimer);
    JS_FreeContext(js.context);
    JS_FreeRuntime(js.runtime);
    const auto calls = std::exchange(m_calls, {});
    for (const Done &done : calls)
        done({}, QStringLiteral("The extension was stopped"));
}

void ScriptRuntime::call(const QString &method, const QJsonArray &arguments, Done done)
{
    if (!m_error.isEmpty())
        return done({}, m_error);
    Engine &js = *m_engine;
    const int id = ++m_lastCall;
    m_calls.insert(id, std::move(done));
    QTimer::singleShot(kLongestCall, this, [this, id] { finish(id, {}, QStringLiteral("No answer")); });

    js.running.start();
    JSValue values[]{JS_NewInt32(js.context, id), js.value(method),
                     js.value(QString::fromUtf8(QJsonDocument(arguments).toJson(QJsonDocument::Compact)))};
    const JSValue result = JS_Call(js.context, js.call, JS_UNDEFINED, 3, values);
    QString error;
    if (JS_IsException(result))
        error = js.takeException();
    JS_FreeValue(js.context, result);
    for (const JSValue value : values)
        JS_FreeValue(js.context, value);
    runJobs();
    if (!error.isEmpty())
        finish(id, {}, error);
}

bool ScriptRuntime::isPrivateHost(const QString &host)
{
    const QString name = host.toLower();
    QHostAddress address(name);
    if (address.isNull())
        return name.endsWith(u".localhost") || name.endsWith(u".local") || !name.contains(u'.');
    bool isIpv4 = false;
    if (const quint32 ipv4 = address.toIPv4Address(&isIpv4); isIpv4)
        address = QHostAddress(ipv4); // Also when written as IPv6.
    return !address.isGlobal() || address.isPrivateUse();
}

bool ScriptRuntime::mayReach(const QUrl &address) const
{
    if (!address.isValid() || (address.scheme() != u"https" && address.scheme() != u"http") || address.host().isEmpty())
        return false;
    if (!isPrivateHost(address.host()))
        return true;
    // Only the user's own server that this extension is for.
    const auto names = [&](const QJsonValue &value) { return QUrl(value.toString()).host() == address.host(); };
    if (names(m_setup.source.value(u"baseUrl")))
        return true;
    for (const QJsonValue &option : m_setup.options) {
        if (names(option))
            return true;
    }
    return false;
}

void ScriptRuntime::finish(int id, const QJsonValue &result, const QString &error)
{
    if (const Done done = m_calls.take(id))
        done(result, error);
}

void ScriptRuntime::answer(QNetworkReply *reply)
{
    reply->deleteLater();
    Engine &js = *m_engine;
    const Engine::Request request = js.requests.take(reply);
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    // An error page is an answer, too. An aborted one is not.
    const bool answered = status > 0 && reply->error() != QNetworkReply::OperationCanceledError
        && reply->error() != QNetworkReply::TooManyRedirectsError && reply->error() != QNetworkReply::RemoteHostClosedError;
    JSValue argument;
    if (answered) {
        QJsonObject headers;
        for (const auto &[name, value] : reply->rawHeaderPairs())
            headers.insert(QString::fromLatin1(name).toLower(), QString::fromUtf8(value).replace(u'\n', u','));
        argument = js.fromJson(QJsonObject{
            {QStringLiteral("body"), decoded(reply->readAll(), reply->rawHeader("Content-Type"))},
            {QStringLiteral("headers"), headers},
            {QStringLiteral("isRedirect"), status >= 300 && status < 400},
            {QStringLiteral("reasonPhrase"), reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString()},
            {QStringLiteral("statusCode"), status},
            {QStringLiteral("request"), request.asked},
        });
    } else {
        argument = JS_NewError(js.context);
        JS_SetPropertyStr(js.context, argument, "message", js.value(reply->errorString()));
    }
    js.running.start();
    JS_FreeValue(js.context, JS_Call(js.context, answered ? request.resolve : request.reject, JS_UNDEFINED, 1, &argument));
    JS_FreeValue(js.context, argument);
    JS_FreeValue(js.context, request.resolve);
    JS_FreeValue(js.context, request.reject);
    runJobs();
}

void ScriptRuntime::runJobs()
{
    JSContext *context = nullptr;
    while (const int result = JS_ExecutePendingJob(m_engine->runtime, &context)) {
        if (result < 0)
            qCWarning(lcScript).noquote() << m_setup.name + u':' << m_engine->takeException();
    }
}

} // namespace tempest
