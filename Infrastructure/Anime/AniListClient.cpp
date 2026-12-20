#include "AniListClient.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>

namespace tempest {
namespace {

constexpr qint64 kLargestAnswer = 16 * 1024 * 1024;

} // namespace

AniListClient::AniListClient(Options options, QObject *parent)
    : QObject(parent), m_options(std::move(options)), m_network(new QNetworkAccessManager(this))
{
    m_delay.setSingleShot(true);
    connect(&m_delay, &QTimer::timeout, this, &AniListClient::send);
}

int AniListClient::ask(const QString &query, const QJsonObject &variables, Done done, const QString &token, bool urgent)
{
    const QJsonObject body{{QStringLiteral("query"), query}, {QStringLiteral("variables"), variables}};
    const Question question{++m_lastId, QJsonDocument(body).toJson(QJsonDocument::Compact), token, std::move(done)};
    m_questions.insert(!urgent ? m_questions.size() : m_reply ? 1 : 0, question);
    schedule();
    return question.id;
}

void AniListClient::cancel(int id)
{
    const auto question = std::ranges::find(m_questions, id, &Question::id);
    if (question == m_questions.end())
        return;
    if (question == m_questions.begin() && m_reply) {
        QNetworkReply *reply = std::exchange(m_reply, nullptr);
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
    m_questions.erase(question);
    schedule();
}

void AniListClient::schedule()
{
    if (m_reply)
        return;
    if (m_questions.isEmpty())
        return m_delay.stop();
    const qint64 gap = m_lastSent.isValid() ? m_options.gapMs - m_lastSent.elapsed() : 0;
    m_delay.start(std::chrono::milliseconds(std::max({qint64(0), gap, m_pausedUntilMs - QDateTime::currentMSecsSinceEpoch()})));
}

void AniListClient::send()
{
    m_lastSent.start();
    QNetworkRequest request(m_options.address);
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("TempestPlayer/%1").arg(QCoreApplication::applicationVersion()));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("Accept", "application/json");
    if (!m_questions.constFirst().token.isEmpty())
        request.setRawHeader("Authorization", "Bearer " + m_questions.constFirst().token.toUtf8());
    // The sign-in must not follow to another address.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    request.setTransferTimeout(20'000);
    m_reply = m_network->post(request, m_questions.constFirst().body);
    connect(m_reply, &QNetworkReply::downloadProgress, this, [reply = m_reply](qint64 received) {
        if (received > kLargestAnswer)
            reply->abort();
    });
    connect(m_reply, &QNetworkReply::finished, this, &AniListClient::receive);
}

void AniListClient::receive()
{
    QNetworkReply *reply = std::exchange(m_reply, nullptr);
    reply->deleteLater();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 429) {
        const int seconds = reply->hasRawHeader("Retry-After") ? reply->rawHeader("Retry-After").toInt() : 60;
        m_pausedUntilMs = QDateTime::currentMSecsSinceEpoch() + qBound(5, seconds, 3600) * 1000LL;
        return schedule();
    }
    const QJsonDocument document = QJsonDocument::fromJson(reply->readAll());
    Answer answer{.data = {}, .status = status, .error = document[u"errors"][0][u"message"].toString()};
    if (reply->error() == QNetworkReply::NoError && answer.error.isEmpty() && document[u"data"].isObject())
        answer.data = document[u"data"];
    const Done done = m_questions.takeFirst().done;
    schedule();
    done(answer);
}

} // namespace tempest
