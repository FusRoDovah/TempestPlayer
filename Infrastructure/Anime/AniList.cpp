#include "AniList.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>

namespace tempest {
namespace {

constexpr qint64 kLargestAnswer = 8 * 1024 * 1024;
constexpr qint64 kDayMs = 24LL * 60 * 60 * 1000;

QString question()
{
    return QStringLiteral(
        "query($search:String,$id:Int){Page(perPage:25){media(search:$search,id:$id,type:ANIME,isAdult:false,sort:SEARCH_MATCH){"
        "id title{romaji english native}synonyms format status episodes seasonYear averageScore genres "
        "description(asHtml:false)coverImage{extraLarge large}studios(isMain:true){nodes{name}}}}}");
}

AnimeEntry::Format formatOf(const QString &name)
{
    static const QHash<QString, AnimeEntry::Format> formats{
        {QStringLiteral("TV"), AnimeEntry::Format::Series},    {QStringLiteral("ONA"), AnimeEntry::Format::Web},
        {QStringLiteral("TV_SHORT"), AnimeEntry::Format::Short}, {QStringLiteral("OVA"), AnimeEntry::Format::Ova},
        {QStringLiteral("SPECIAL"), AnimeEntry::Format::Special}, {QStringLiteral("MOVIE"), AnimeEntry::Format::Film},
    };
    return formats.value(name, AnimeEntry::Format::Other);
}

QStringList textsOf(const QJsonArray &array)
{
    QStringList result;
    for (const QJsonValue &value : array)
        result.append(value.toString());
    return result;
}

QString hashOf(const QString &text)
{
    return QString::fromLatin1(QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha1).toHex());
}

bool write(const QString &path, const QByteArray &content)
{
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size() && file.commit();
}

void limitSize(QNetworkReply *reply)
{
    QObject::connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received) {
        if (received > kLargestAnswer)
            reply->abort();
    });
}

void describe(QNetworkRequest &request)
{
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("TempestPlayer/%1").arg(QCoreApplication::applicationVersion()));
    request.setTransferTimeout(20'000);
}

/// Days until an answer is asked for again.
int lifetimeOf(const QJsonArray &media)
{
    if (media.isEmpty())
        return 30;
    const bool changes = std::ranges::any_of(media, [](const QJsonValue &item) {
        const QString status = item[u"status"].toString();
        return status == u"RELEASING" || status == u"NOT_YET_RELEASED";
    });
    return changes ? 7 : 60;
}

} // namespace

AniList::AniList(Options options, QObject *parent)
    : QObject(parent), m_options(std::move(options)), m_network(new QNetworkAccessManager(this))
{
    m_delay.setSingleShot(true);
    connect(&m_delay, &QTimer::timeout, this, &AniList::ask);
}

QString AniList::fileFor(const Query &query) const
{
    if (m_options.folder.isEmpty())
        return {};
    const QString key = query.id > 0 ? QString::number(query.id) : QStringLiteral("title\n") + query.title.toCaseFolded();
    return QDir(m_options.folder).filePath(hashOf(key) + QStringLiteral(".json"));
}

std::optional<AniList::Answer> AniList::kept(const Query &query) const
{
    QFile file(fileFor(query));
    if (file.fileName().isEmpty() || !file.open(QIODevice::ReadOnly))
        return std::nullopt;
    const QJsonObject record = QJsonDocument::fromJson(file.readAll()).object();
    if (!record[u"media"].isArray())
        return std::nullopt;
    const QJsonArray media = record[u"media"].toArray();
    const qint64 age = QDateTime::currentMSecsSinceEpoch() - record[u"asked"].toInteger();
    return Answer{media, age < 0 || age > lifetimeOf(media) * kDayMs};
}

void AniList::keep(const QJsonArray &media) const
{
    const QString path = fileFor(m_query);
    if (path.isEmpty() || !QDir().mkpath(m_options.folder))
        return;
    const QJsonObject record{{QStringLiteral("asked"), QDateTime::currentMSecsSinceEpoch()}, {QStringLiteral("media"), media}};
    write(path, QJsonDocument(record).toJson(QJsonDocument::Compact));
}

void AniList::find(const Query &query, Done done)
{
    cancel();
    if (const std::optional<Answer> answer = kept(query); answer && !answer->isOld)
        return done(entriesOf(answer->media));
    m_query = query;
    m_done = std::move(done);
    schedule();
}

void AniList::cancel()
{
    m_delay.stop();
    m_done = {};
    if (QNetworkReply *reply = std::exchange(m_reply, nullptr)) {
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
}

void AniList::schedule(qint64 waitMs)
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (waitMs > 0)
        m_pausedUntilMs = now + waitMs;
    const qint64 gap = m_lastAsked.isValid() ? m_options.gapMs - m_lastAsked.elapsed() : 0;
    m_delay.start(std::chrono::milliseconds(std::max({qint64(0), gap, m_pausedUntilMs - now})));
}

void AniList::ask()
{
    m_lastAsked.start();
    QNetworkRequest request(m_options.address);
    describe(request);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("Accept", "application/json");
    const QJsonObject wanted = m_query.id > 0 ? QJsonObject{{QStringLiteral("id"), m_query.id}}
                                              : QJsonObject{{QStringLiteral("search"), m_query.title}};
    const QJsonObject body{{QStringLiteral("query"), question()}, {QStringLiteral("variables"), wanted}};
    m_reply = m_network->post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    limitSize(m_reply);
    connect(m_reply, &QNetworkReply::finished, this, [this, reply = m_reply] {
        m_reply = nullptr;
        reply->deleteLater();
        if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 429)
            return schedule(qBound(5, reply->hasRawHeader("Retry-After") ? reply->rawHeader("Retry-After").toInt() : 60, 3600) * 1000LL);
        const QJsonValue media = QJsonDocument::fromJson(reply->readAll())[u"data"][u"Page"][u"media"];
        if (reply->error() != QNetworkReply::NoError || !media.isArray())
            return fail();
        keep(media.toArray());
        if (const Done done = std::exchange(m_done, {}))
            done(entriesOf(media.toArray()));
    });
}

void AniList::fail()
{
    const Done done = std::exchange(m_done, {});
    if (!done)
        return;
    // An old answer is better than none.
    const std::optional<Answer> answer = kept(m_query);
    done(answer ? std::optional(entriesOf(answer->media)) : std::nullopt);
}

void AniList::loadCover(const AnimeEntry &entry, CoverDone done)
{
    const QUrl address(entry.coverAddress);
    if (m_options.folder.isEmpty() || address.isEmpty()
        || (address.scheme() != u"https" && address.host() != m_options.address.host()))
        return done({});
    const QString path = QDir(m_options.folder).filePath(hashOf(entry.coverAddress) + QStringLiteral(".cover"));
    if (QFile::exists(path))
        return done(QUrl::fromLocalFile(path));
    QNetworkRequest request(address);
    describe(request);
    QNetworkReply *reply = m_network->get(request);
    limitSize(reply);
    connect(reply, &QNetworkReply::finished, this, [this, reply, path, done = std::move(done)] {
        reply->deleteLater();
        const bool isPicture = reply->error() == QNetworkReply::NoError
            && reply->header(QNetworkRequest::ContentTypeHeader).toString().startsWith(u"image/");
        const QByteArray content = reply->readAll();
        const bool isKept = isPicture && !content.isEmpty() && QDir().mkpath(m_options.folder) && write(path, content);
        done(isKept ? QUrl::fromLocalFile(path) : QUrl());
    });
}

QList<AnimeEntry> AniList::entriesOf(const QJsonArray &media)
{
    QList<AnimeEntry> result;
    for (const QJsonValue &item : media) {
        AnimeEntry entry;
        entry.id = item[u"id"].toInt();
        const QJsonValue title = item[u"title"];
        for (const QString &name : {title[u"english"].toString(), title[u"romaji"].toString(), title[u"native"].toString()}) {
            if (!name.isEmpty())
                entry.names.append(name);
        }
        if (entry.id <= 0 || entry.names.isEmpty())
            continue;
        entry.title = entry.names.constFirst();
        entry.synonyms = textsOf(item[u"synonyms"].toArray());
        entry.description = plainText(item[u"description"].toString());
        const QString large = item[u"coverImage"][u"extraLarge"].toString();
        entry.coverAddress = large.isEmpty() ? item[u"coverImage"][u"large"].toString() : large;
        entry.format = formatOf(item[u"format"].toString());
        entry.episodes = item[u"episodes"].toInt();
        entry.year = item[u"seasonYear"].toInt();
        entry.score = item[u"averageScore"].toInt();
        entry.genres = textsOf(item[u"genres"].toArray());
        entry.studio = item[u"studios"][u"nodes"][0][u"name"].toString();
        result.append(entry);
    }
    return result;
}

QString AniList::plainText(const QString &description)
{
    static const QRegularExpression spoiler(QStringLiteral("~!.*?!~"), QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression lineBreak(QStringLiteral("\\s*<br\\s*/?>\\s*"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression tag(QStringLiteral("</?[a-zA-Z][^>]*>"));
    static const QRegularExpression source(QStringLiteral("\\(source:[^)]*\\)"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression gap(QStringLiteral("\\s*\\n\\s*"));
    static const QRegularExpression code(QStringLiteral("&#(x?)([0-9a-fA-F]{1,6});"));

    QString text = description;
    text.remove(spoiler).replace(lineBreak, QStringLiteral("\n")).remove(tag).remove(source);
    for (qsizetype at = 0;;) {
        const QRegularExpressionMatch match = code.match(text, at);
        if (!match.hasMatch())
            break;
        const char32_t letter = match.captured(2).toUInt(nullptr, match.captured(1).isEmpty() ? 10 : 16);
        const QString plain = letter >= 0x20 && letter <= 0x10ffff ? QString::fromUcs4(&letter, 1) : QString();
        text.replace(match.capturedStart(), match.capturedLength(), plain);
        at = match.capturedStart() + plain.size();
    }
    static const QList<std::pair<const char *, const char *>> signs{{"&quot;", "\""}, {"&apos;", "'"}, {"&lt;", "<"}, {"&gt;", ">"}, {"&nbsp;", " "},
                                                                    {"&mdash;", "\u2014"}, {"&ndash;", "\u2013"}, {"&hellip;", "\u2026"}, {"&rsquo;", "\u2019"},
                                                                    {"&lsquo;", "\u2018"}, {"&ldquo;", "\u201c"}, {"&rdquo;", "\u201d"}, {"&amp;", "&"}};
    for (const auto &[name, sign] : signs)
        text.replace(QLatin1String(name), QString::fromUtf8(sign));
    return text.trimmed().replace(gap, QStringLiteral("\n\n"));
}

} // namespace tempest
