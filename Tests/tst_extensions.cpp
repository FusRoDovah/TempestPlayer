#include "Cipher.h"
#include "Controllers/ExtensionController.h"
#include "HtmlDocument.h"
#include "JsonSettingsStore.h"
#include "MangayomiExtensions.h"
#include "ScriptRuntime.h"

#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

using namespace tempest;

// Runs extensions against a small website on this computer.
class TestExtensions : public QObject {
    Q_OBJECT

    QTcpServer m_server;
    QHash<QByteArray, QByteArray> m_pages;
    QList<QByteArray> m_requests;

    QString site() const { return QStringLiteral("http://127.0.0.1:%1").arg(m_server.serverPort()); }

    struct Answer {
        QJsonValue result;
        QString error;
    };
    static Answer ask(IExtensionHost &host, const QString &id, const QString &method, const QJsonArray &arguments = {})
    {
        std::optional<Answer> answer;
        host.call(id, method, arguments, [&](const QJsonValue &result, const QString &error) { answer = {result, error}; });
        return QTest::qWaitFor([&] { return answer.has_value(); }, 20'000) ? *answer : Answer{{}, QStringLiteral("timeout")};
    }
    /// Runs the body of a method.
    static Answer run(const QByteArray &body, const QJsonObject &source = {})
    {
        ScriptRuntime runtime({.name = QStringLiteral("Test"),
                               .code = "class DefaultExtension extends MProvider { async go(a, b) { " + body + " } }",
                               .source = source,
                               .options = {},
                               .stored = {},
                               .store = {}});
        std::optional<Answer> answer;
        runtime.call(QStringLiteral("go"), {QStringLiteral("x"), 2},
                     [&](const QJsonValue &result, const QString &error) { answer = {result, error}; });
        return QTest::qWaitFor([&] { return answer.has_value(); }, 20'000) ? *answer : Answer{{}, QStringLiteral("timeout")};
    }

private slots:
    void initTestCase()
    {
        connect(&m_server, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *socket = m_server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [this, socket] {
                const QByteArray request = socket->readAll();
                m_requests.append(request);
                const QByteArray path = request.split(' ').value(1);
                if (path == "/away") {
                    socket->write("HTTP/1.1 302 Found\r\nLocation: http://192.168.255.1/\r\nContent-Length: 0\r\n\r\n");
                    return;
                }
                // Pages without a query answer every query.
                const QByteArray page = m_pages.contains(path) ? path : path.split('?').constFirst();
                const bool known = m_pages.contains(page);
                const QByteArray body = known ? m_pages.value(page) : QByteArrayLiteral("Nothing here");
                socket->write((known ? "HTTP/1.1 200 OK\r\nX-Test: Yes\r\n" : "HTTP/1.1 404 Not Found\r\n")
                              + QByteArray("Content-Type: text/html\r\nContent-Length: ") + QByteArray::number(body.size())
                              + "\r\n\r\n" + body);
            });
        });
        QVERIFY(m_server.listen(QHostAddress::LocalHost));
    }
    void init() { m_requests.clear(); }

    void findsElements_data()
    {
        QTest::addColumn<QString>("selector");
        QTest::addColumn<QString>("expected");
        const auto row = [](const char *selector, const char *expected) {
            QTest::newRow(selector) << QString::fromUtf8(selector) << QString::fromUtf8(expected);
        };
        row("li", "One,Two,Three,Four");
        row("LI.a", "One,Three");
        row("li.a.b", "Three");
        row("#list > li:first-child", "One");
        row("ul li:last-child", "Four");
        row("li:nth-child(2)", "Two");
        row("li:nth-child(odd)", "One,Three");
        row("li:nth-child(-n+2)", "One,Two");
        row("li:nth-last-child(1)", "Four");
        row("li:eq(0), li:gt(2)", "One,Four");
        row("li:not(.a)", "Two,Four");
        row("li:has(a)", "Two");
        row("li:has(> a[href^='/two'])", "Two");
        row("li:has(+ li.b)", "Two");
        row("li:contains(thr)", "Three");
        row("li:contains('wo') + li", "Three");
        row("li ~ li.a", "Three");
        row("a[href=/two?x=1]", "Two");
        row("a[href$=\"=1\"][title~=big]", "Two");
        row("[data-n='4' i]", "Four");
        row("li:matches(^t)", "Two,Three");
        row("script:contains(var x = {)", "var x = {};");
        row("dt:contains(Genre) + dd a", "Fantasy");
        row("> li", "");
        row("li[", "");
        row("li:unknown(1)", "");
        row("", "");
    }
    void findsElements()
    {
        QFETCH(QString, selector);
        const HtmlNode page = HtmlNode::parse(
            "<html><body><ul id=list><li class='a'>One<li><a href='/two?x=1' title='very big'>Two</a></li>"
            "<li class='b a'>Three</li><li data-n=4>Four</li></ul><script>var x = {};</script>"
            "<dl><dt>Genre:</dt><dd><a>Fantasy</a></dd></dl></body></html>");
        QStringList found;
        for (const HtmlNode &node : page.select(selector))
            found.append(node.text());
        QTEST(found.join(u','), "expected");
    }
    void relativeSelectorsStartAtTheElement()
    {
        const HtmlNode list = HtmlNode::parse("<div><p>a</p><section><p>b</p></section></div>").select(QStringLiteral("div"), true).constFirst();
        QCOMPARE(list.select(QStringLiteral("p")).size(), 2);
        QCOMPARE(list.select(QStringLiteral("> p")).size(), 1);
    }

    void encrypts()
    {
        // From NIST SP 800-38A, with the padding block left to the round trip.
        const QByteArray key = QByteArray::fromHex("2b7e151628aed2a6abf7158809cf4f3c");
        const QByteArray iv = QByteArray::fromHex("000102030405060708090a0b0c0d0e0f");
        const QByteArray plain = QByteArray::fromHex("6bc1bee22e409f96e93d7e117393172a");
        const std::optional<QByteArray> encrypted = cipher::encrypt(plain, key, iv);
        QVERIFY(encrypted);
        QCOMPARE(encrypted->first(16).toHex(), "7649abac8119b246cee98e9b12e9197d");
        QCOMPARE(cipher::decrypt(*encrypted, key, iv), plain);
        QVERIFY(!cipher::encrypt(plain, "short", iv));
        QCOMPARE(cipher::decryptWithPassword(cipher::encryptWithPassword("hello", "secret"), "secret"), "hello");
        QVERIFY(!cipher::decryptWithPassword("bm9uc2Vuc2U=", "secret"));
    }

    void scriptsHaveWhatTheyExpect()
    {
        QCOMPARE(run("return a + b;").result.toString(), QStringLiteral("x2"));
        QCOMPARE(run("return 'a=b=c'.substringAfter('=') + 'a=b=c'.substringBefore('=') + '[x]'.substringBetween('[', ']');").result.toString(),
                 QStringLiteral("b=cax"));
        QCOMPARE(run("return new Document('<p class=\"c\"><b>1</b>2</p>').selectFirst('p').innerHtml;").result.toString(),
                 QStringLiteral("<b>1</b>2"));
        // A missing element is empty, not null.
        QCOMPARE(run("const e = new Document('').selectFirst('p'); return [e.text, e.attr('x'), e.selectFirst('b').getHref];").result.toArray(),
                 (QJsonArray{QString(), QString(), QString()}));
        QCOMPARE(run("return new Document('<a href=\"/x\">y</a>').body.children[0].getHref;").result.toString(), QStringLiteral("/x"));
        QCOMPARE(run("return new Document('<p id=a>1</p><p>2</p>').getElementById('a').nextElementSibling.text;").result.toString(),
                 QStringLiteral("2"));
        QCOMPARE(run("return await new Promise(done => setTimeout(done, 5, 'later'));").result.toString(), QStringLiteral("later"));
        QCOMPARE(run("return atob(btoa('abc'));").result.toString(), QStringLiteral("abc"));
        QCOMPARE(run("return cryptoHandler(cryptoHandler('hi', '0123456789abcdef', '0123456789abcdef', true), "
                     "'0123456789abcdef', '0123456789abcdef', false);").result.toString(), QStringLiteral("hi"));
        // What cannot be decrypted stays as it is, as in Mangayomi.
        QCOMPARE(run("return cryptoHandler('00:01 --> 00:02', '0123456789abcdef', '0123456789abcdef', false);").result.toString(),
                 QStringLiteral("00:01 --> 00:02"));
        QCOMPARE(run("return cryptoHandler('12', '0123456789abcdef', '0123456789abcdef', false);").result.toString(), QStringLiteral("12"));
        QCOMPARE(run("return unpackJs(\"eval(function(p,a,c,k,e,d){return p}('0 1=\\\\'2\\\\';',3,3,'var|x|hello'.split('|'),0,{}))\");").result.toString(),
                 QStringLiteral("var x='hello';"));
        QCOMPARE(run("return this.source.baseUrl;", {{QStringLiteral("baseUrl"), QStringLiteral("https://a.example")}}).result.toString(),
                 QStringLiteral("https://a.example"));
    }

    void scriptsCannotDoHarm()
    {
        QCOMPARE(run("throw new Error('broken');").error, QStringLiteral("broken"));
        QVERIFY(run("return await streamTapeExtractor('https://a.example');").error.contains(u"not supported"));
        QVERIFY(run("const f = () => f() + 1; return f();").error.contains(u"call stack", Qt::CaseInsensitive));
        QVERIFY(!run("const all = []; while (true) all.push(new Array(1e6).fill(1));").error.isEmpty());
        QCOMPARE(run("return [typeof require, typeof std, typeof os, typeof host];").result.toArray(),
                 (QJsonArray{QStringLiteral("undefined"), QStringLiteral("undefined"), QStringLiteral("undefined"), QStringLiteral("undefined")}));
        // Other computers at home are out of reach, also through a redirect.
        for (const char *address : {"http://192.168.0.1/", "http://localhost/", "http://[::1]/", "http://router/", "file:///C:/x", "http://2130706433/"})
            QVERIFY2(run("return await new Client().get('" + QByteArray(address) + "');").error.contains(u"not allowed"), address);
        const QJsonObject own{{QStringLiteral("baseUrl"), site()}};
        QVERIFY(!run("return await new Client().get('" + site().toUtf8() + "/away');", own).error.isEmpty());
        QCOMPARE(m_requests.size(), 1);
    }

    void endlessScriptsAreStopped()
    {
        QElapsedTimer timer;
        timer.start();
        QVERIFY(!run("while (true) {}").error.isEmpty());
        QVERIFY(timer.elapsed() < 15'000);
    }

    void requestsWork()
    {
        const QJsonObject own{{QStringLiteral("baseUrl"), site()}};
        const QByteArray address = site().toUtf8();
        m_pages["/page"] = "Grüße";
        Answer answer = run("return await new Client().get('" + address + "/page', {'X-Mine': 'one'});", own);
        QCOMPARE(answer.error, QString());
        QCOMPARE(answer.result[u"body"].toString(), QStringLiteral("Grüße"));
        QCOMPARE(answer.result[u"statusCode"].toInt(), 200);
        QCOMPARE(answer.result[u"headers"][u"x-test"].toString(), QStringLiteral("Yes"));
        QVERIFY(m_requests.constLast().contains("X-Mine: one") || m_requests.constLast().contains("x-mine: one"));
        answer = run("return await new Client().get('" + address + "/missing');", own);
        QCOMPARE(answer.result[u"statusCode"].toInt(), 404);
        QCOMPARE(answer.result[u"body"].toString(), QStringLiteral("Nothing here"));
        run("return await new Client().post('" + address + "/page', {}, {a: 'b c', d: 1});", own);
        QVERIFY(m_requests.constLast().startsWith("POST"));
        QVERIFY(m_requests.constLast().endsWith("a=b%20c&d=1"));
        run("return await new Client().post('" + address + "/page', {'Content-Type': 'application/json'}, {a: 1});", own);
        QVERIFY(m_requests.constLast().endsWith("{\"a\":1}"));
        QVERIFY(!run("return await new Client().get('http://127.0.0.1:1/');", own).error.isEmpty());
    }

    void readsRepositories()
    {
        const QByteArray json =
            "[{'id': 7, 'name': 'Good', 'lang': 'en', 'version': '1.0', 'itemType': 1, 'sourceCodeLanguage': 1, 'sourceCodeUrl': 'good.js'},"
            "{'name': 'Old', 'lang': 'en', 'isManga': false, 'sourceCodeLanguage': 1, 'sourceCodeUrl': 'https://a.example/old.js'},"
            "{'id': 8, 'name': 'Dart', 'itemType': 1, 'sourceCodeLanguage': 0, 'sourceCodeUrl': 'a.dart'},"
            "{'id': 9, 'name': 'Manga', 'itemType': 0, 'sourceCodeLanguage': 1, 'sourceCodeUrl': 'a.js'},"
            "{'id': 10, 'name': 'Unsafe', 'itemType': 1, 'sourceCodeLanguage': 1, 'sourceCodeUrl': 'http://a.example/a.js'},"
            "{'id': '../../evil', 'name': 'Evil', 'itemType': 1, 'sourceCodeLanguage': 1, 'sourceCodeUrl': 'a.js'}]";
        const auto index = MangayomiExtensions::readIndex(QByteArray(json).replace('\'', '"'), QUrl(QStringLiteral("https://a.example/repo/index.json")));
        QVERIFY(index);
        QCOMPARE(index->extensions.size(), 3);
        QCOMPARE(index->unsupported, 3);
        QCOMPARE(index->extensions[0].id, QStringLiteral("7"));
        QCOMPARE(index->extensions[0].code, QUrl(QStringLiteral("https://a.example/repo/good.js")));
        for (const ExtensionInfo &extension : index->extensions)
            QVERIFY(!extension.id.contains(u'.') && !extension.id.contains(u'/'));
        QVERIFY(!MangayomiExtensions::readIndex("<html>", {}));
    }

    void installsFromFiles()
    {
        QTemporaryDir folder;
        QTemporaryDir own;
        const auto write = [&](const char *name, const QByteArray &data) {
            QFile file(own.filePath(QLatin1String(name)));
            return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
        };
        const QByteArray list = R"([{"id":5,"name":"Mine","itemType":1,"sourceCodeLanguage":1,"sourceCodeUrl":"src/../mine.js"},
            {"id":6,"name":"Far","itemType":1,"sourceCodeLanguage":1,"sourceCodeUrl":"file:\/\/other/share/x.js"},
            {"id":8,"name":"Web","itemType":1,"sourceCodeLanguage":1,"sourceCodeUrl":"https:\/\/a.example/x.js"}])";
        QVERIFY(write("index.json", list));
        QVERIFY(write("mine.js", "class DefaultExtension extends MProvider { async go() { return 3; } }"));
        const QByteArray single = R"({"id":7,"name":"Single","itemType":1,"sourceCodeLanguage":1})";
        QVERIFY(write("single.json", single));
        QVERIFY(write("single.js", "class DefaultExtension extends MProvider { async go() { return 4; } }"));
        const QByteArray other = R"({"hello":1})";
        QVERIFY(write("other.json", other));

        MangayomiExtensions extensions(folder.path());
        ExtensionIndex index;
        QString error;
        const auto fetch = [&](const char *name) {
            extensions.fetchIndex(QUrl::fromLocalFile(own.filePath(QLatin1String(name))), [&](const ExtensionIndex &answer, const QString &problem) {
                index = answer;
                error = problem;
            });
            return error.isEmpty();
        };
        const auto install = [&] {
            extensions.install(index.extensions.value(0), [&](const QString &problem) { error = problem; });
            return error.isEmpty();
        };
        QVERIFY(fetch("index.json"));
        QCOMPARE(index.extensions.size(), 2);
        QCOMPARE(index.unsupported, 1); // Not from another computer.
        QVERIFY(install());
        QVERIFY(fetch("single.json"));
        QCOMPARE(index.extensions.size(), 1);
        QVERIFY(install());
        QCOMPARE(ask(extensions, QStringLiteral("5"), QStringLiteral("go")).result.toInt(), 3);
        QCOMPARE(ask(extensions, QStringLiteral("7"), QStringLiteral("go")).result.toInt(), 4);
        QVERIFY(!fetch("other.json"));
        QVERIFY(!fetch("missing.json"));
        // A list from the internet cannot reach files here.
        const auto web = MangayomiExtensions::readIndex(R"([{"id":5,"name":"Evil","itemType":1,"sourceCodeLanguage":1,"sourceCodeUrl":"file:\/\/\/C:/x.js"},
            {"id":6,"name":"None","itemType":1,"sourceCodeLanguage":1}])", QUrl(QStringLiteral("https://a.example/index.json")));
        QCOMPARE(web->extensions.size(), 0);
        QCOMPARE(web->unsupported, 2);
    }

    /// The example that new extensions start with works.
    void runsTheExample()
    {
        QTemporaryDir folder;
        QString id;
        {
            MangayomiExtensions host(folder.path());
            JsonSettingsStore settings{QString()};
            ExtensionController extensions(host, settings);
            QVariantMap draft = extensions.draft({});
            draft[QStringLiteral("name")] = QStringLiteral("Mine");
            id = extensions.saveDraft(draft);
            QTRY_VERIFY(extensions.draftState() != ExtensionController::DraftTesting);
            QCOMPARE(extensions.draftResult(), QStringLiteral("Saved. It lists 1 title."));
            extensions.openSource(id);
            QTRY_COMPARE(extensions.results()->rowCount(), 1);
            extensions.openItem(0);
            QTRY_COMPARE(extensions.streams().size(), 1); // Its only episode opens by itself.
            draft[QStringLiteral("id")] = id;
            draft[QStringLiteral("script")] = QStringLiteral("class {");
            QCOMPARE(extensions.saveDraft(draft), id);
            QTRY_COMPARE(extensions.draftState(), ExtensionController::DraftFails);
        }
        const MangayomiExtensions host(folder.path());
        QCOMPARE(host.installed().size(), 1);
        QVERIFY(host.installed().constFirst().own);
        QCOMPARE(host.script(id), QStringLiteral("class {"));
    }

    void runsTheFullTemplate()
    {
        m_pages["/advancedsearch.php"] = R"({"response": {"numFound": 1, "docs": [{"identifier": "show", "title": "Show"}]}})";
        m_pages["/metadata/show"] = R"({"metadata": {"title": "Show", "description": "<b>Old</b> show", "subject": "TV; Comedy"},
            "files": [{"name": "e2.mp4", "source": "original"}, {"name": "e1.mp4", "source": "original", "height": "480"},
                      {"name": "e1.ogv", "source": "derivative", "original": "e1.mp4", "height": "300"},
                      {"name": "e1.srt", "source": "original"}, {"name": "e1.avi", "source": "original"}]})";
        QTemporaryDir folder;
        MangayomiExtensions host(folder.path());
        JsonSettingsStore settings{QString()};
        ExtensionController extensions(host, settings);
        const QVariantList examples = ExtensionController::examples();
        QCOMPARE(examples.size(), 2);
        QVariantMap draft = examples.at(1).toMap();
        QVERIFY(draft[QStringLiteral("script")].toString().contains(u"getSourcePreferences"));
        QCOMPARE(draft[QStringLiteral("website")].toString(), QStringLiteral("https://archive.org"));
        draft[QStringLiteral("name")] = QStringLiteral("Full");
        draft[QStringLiteral("website")] = site();
        const QString id = extensions.saveDraft(draft);
        QTRY_VERIFY(extensions.draftState() != ExtensionController::DraftTesting);
        QCOMPARE(extensions.draftResult(), QStringLiteral("Saved. It lists 1 title."));
        QVERIFY(m_requests.constLast().contains("collection%3Aprelinger")); // The setting's default.

        extensions.openSource(id);
        QTRY_COMPARE(extensions.results()->rowCount(), 1);
        extensions.openItem(0);
        // One format only, in order.
        QTRY_COMPARE(extensions.episodes().size(), 2);
        QCOMPARE(extensions.episodes().at(0).toMap().value(QStringLiteral("title")).toString(), QStringLiteral("Episode 1"));
        QCOMPARE(extensions.item().toMap().value(QStringLiteral("description")).toString(), QStringLiteral("Old show"));
        extensions.openEpisode(0);
        QTRY_COMPARE(extensions.streams().size(), 2);
        const QVariantMap best = extensions.streams().at(0).toMap();
        QCOMPARE(best.value(QStringLiteral("title")).toString(), QStringLiteral("480p"));
        QVERIFY(best.value(QStringLiteral("details")).toString().contains(u"1 subtitle"));
        m_pages.remove("/advancedsearch.php");
        m_pages.remove("/metadata/show");
    }

    void installsAndRuns()
    {
        QTemporaryDir folder;
        m_pages["/index.json"] = QJsonDocument(QJsonArray{QJsonObject{
            {QStringLiteral("id"), 5}, {QStringLiteral("name"), QStringLiteral("Mine")}, {QStringLiteral("itemType"), 1},
            {QStringLiteral("sourceCodeLanguage"), 1}, {QStringLiteral("sourceCodeUrl"), QStringLiteral("mine.js")},
            {QStringLiteral("baseUrl"), site()}}}).toJson();
        m_pages["/list"] = "<div class=item><a href='/one'>One</a></div>";
        m_pages["/mine.js"] = R"js(
            const mangayomiSources = [{ "name": "Mine" }];
            class DefaultExtension extends MProvider {
                constructor() { super(); this.client = new Client(); this.quality = new SharedPreferences().get("quality"); }
                async getPopular(page) {
                    const doc = new Document((await this.client.get(this.source.baseUrl + "/list")).body);
                    return { list: doc.select(".item a").map(a => ({ name: a.text, link: a.getHref })), hasNextPage: page < 2 };
                }
                async read() {
                    const own = new SharedPreferences();
                    const before = own.getString("visits", "0");
                    own.setString("visits", String(Number(before) + 1));
                    return [this.quality, own.get("flag"), before];
                }
                getSourcePreferences() {
                    return [{ key: "quality", listPreference: { valueIndex: 1, entries: ["Low", "High"], entryValues: ["low", "high"] } },
                            { key: "flag", switchPreferenceCompat: { value: true } }];
                }
            })js";
        ExtensionInfo info;
        {
            MangayomiExtensions extensions(folder.path());
            QString error = QStringLiteral("none yet");
            extensions.fetchIndex(QUrl(site() + QStringLiteral("/index.json")), [&](const ExtensionIndex &index, const QString &problem) {
                error = problem;
                info = index.extensions.value(0);
            });
            QTRY_COMPARE(error, QString());
            QCOMPARE(info.name, QStringLiteral("Mine"));
            error = QStringLiteral("none yet");
            extensions.install(info, [&](const QString &problem) { error = problem; });
            QTRY_COMPARE(error, QString());

            const Answer popular = ask(extensions, info.id, QStringLiteral("getPopular"), {1});
            QCOMPARE(popular.error, QString());
            QCOMPARE(popular.result[u"list"][0][u"name"].toString(), QStringLiteral("One"));
            QCOMPARE(popular.result[u"list"][0][u"link"].toString(), QStringLiteral("/one"));
            QCOMPARE(popular.result[u"hasNextPage"].toBool(), true);
            QCOMPARE(ask(extensions, info.id, QStringLiteral("read")).result.toArray(), (QJsonArray{QStringLiteral("high"), true, QStringLiteral("0")}));
            extensions.setOption(info.id, QStringLiteral("quality"), QStringLiteral("low"));
            QCOMPARE(ask(extensions, info.id, QStringLiteral("read")).result.toArray(), (QJsonArray{QStringLiteral("low"), true, QStringLiteral("1")}));
            QTest::qWait(50);
        }
        MangayomiExtensions extensions(folder.path());
        QCOMPARE(extensions.installed().size(), 1);
        QCOMPARE(ask(extensions, info.id, QStringLiteral("read")).result.toArray(), (QJsonArray{QStringLiteral("low"), true, QStringLiteral("2")}));
        extensions.remove(info.id);
        QVERIFY(extensions.installed().isEmpty());
        QVERIFY(QDir(folder.path()).isEmpty());
        QVERIFY(!ask(extensions, info.id, QStringLiteral("read")).error.isEmpty());
    }

    void stopsWhileAScriptIsBusy()
    {
        QTemporaryDir folder;
        m_pages["/busy.js"] = "class DefaultExtension extends MProvider { async go() { while (true) {} } }";
        QElapsedTimer timer;
        {
            MangayomiExtensions extensions(folder.path());
            bool installed = false;
            extensions.install({.id = QStringLiteral("1"), .name = QStringLiteral("Busy"), .code = QUrl(site() + QStringLiteral("/busy.js"))},
                               [&](const QString &) { installed = true; });
            QTRY_VERIFY(installed);
            extensions.call(QStringLiteral("1"), QStringLiteral("go"), {}, [](const QJsonValue &, const QString &) {});
            QTest::qWait(200);
            timer.start();
        }
        QVERIFY(timer.elapsed() < 2'000);
    }

    /// Set TEMPEST_EXTENSIONS to a folder with extensions to see which start.
    void startsForeignExtensions()
    {
        const QString folder = qEnvironmentVariable("TEMPEST_EXTENSIONS");
        if (folder.isEmpty())
            QSKIP("TEMPEST_EXTENSIONS is not set");
        int failed = 0;
        for (const QFileInfo &file : QDir(folder).entryInfoList({QStringLiteral("*.js")}, QDir::Files)) {
            QFile script(file.filePath());
            QVERIFY(script.open(QIODevice::ReadOnly));
            ScriptRuntime runtime({.name = file.baseName(), .code = script.readAll(), .source = {{QStringLiteral("baseUrl"), QStringLiteral("https://a.example")}},
                                   .options = {}, .stored = {}, .store = {}});
            std::optional<Answer> answer;
            runtime.call(QStringLiteral("getSourcePreferences"), {},
                         [&](const QJsonValue &result, const QString &error) { answer = {result, error}; });
            QTRY_VERIFY(answer);
            failed += !answer->error.isEmpty();
            qInfo().noquote() << file.fileName() << (answer->error.isEmpty() ? QStringLiteral("starts, %1 settings").arg(answer->result.toArray().size()) : answer->error);
        }
        QCOMPARE(failed, 0);
    }
};

QTEST_GUILESS_MAIN(TestExtensions)
#include "tst_extensions.moc"
