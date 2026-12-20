#include "AniList.h"

#include "AniListClient.h"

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

constexpr qint64 kLargestCover = 8 * 1024 * 1024;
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

AniList::AniList(AniListClient &client, QString folder, QObject *parent)
    : QObject(parent), m_client(client), m_folder(std::move(folder))
{
}

QString AniList::fileFor(const Query &query) const
{
    if (m_folder.isEmpty())
        return {};
    const QString key = query.id > 0 ? QString::number(query.id) : QStringLiteral("title\n") + query.title.toCaseFolded();
    return QDir(m_folder).filePath(hashOf(key) + QStringLiteral(".json"));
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
    if (path.isEmpty() || !QDir().mkpath(m_folder))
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
    const QJsonObject wanted = query.id > 0 ? QJsonObject{{QStringLiteral("id"), query.id}}
                                            : QJsonObject{{QStringLiteral("search"), query.title}};
    m_question = m_client.ask(question(), wanted, [this](const AniListClient::Answer &answer) {
        m_question = 0;
        const QJsonValue media = answer.data[u"Page"][u"media"];
        if (!media.isArray())
            return fail();
        keep(media.toArray());
        if (const Done done = std::exchange(m_done, {}))
            done(entriesOf(media.toArray()));
    });
}

void AniList::cancel()
{
    m_done = {};
    if (m_question > 0)
        m_client.cancel(std::exchange(m_question, 0));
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
    if (m_folder.isEmpty() || address.isEmpty()
        || (address.scheme() != u"https" && address.host() != m_client.address().host()))
        return done({});
    const QString path = QDir(m_folder).filePath(hashOf(entry.coverAddress) + QStringLiteral(".cover"));
    if (QFile::exists(path))
        return done(QUrl::fromLocalFile(path));
    QNetworkRequest request(address);
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("TempestPlayer/%1").arg(QCoreApplication::applicationVersion()));
    request.setTransferTimeout(20'000);
    QNetworkReply *reply = m_client.network().get(request);
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received) {
        if (received > kLargestCover)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, path, done = std::move(done)] {
        reply->deleteLater();
        const bool isPicture = reply->error() == QNetworkReply::NoError
            && reply->header(QNetworkRequest::ContentTypeHeader).toString().startsWith(u"image/");
        const QByteArray content = reply->readAll();
        const bool isKept = isPicture && !content.isEmpty() && QDir().mkpath(m_folder) && write(path, content);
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
        entry.english = title[u"english"].toString();
        entry.romaji = title[u"romaji"].toString();
        entry.native = title[u"native"].toString();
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
