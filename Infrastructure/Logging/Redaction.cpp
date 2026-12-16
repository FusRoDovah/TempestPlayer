#include "Redaction.h"

#include <QRegularExpression>

namespace tempest {

QString redactSecrets(QString message)
{
    // "Authorization: Bearer abc"
    static const QRegularExpression bearer(
        QStringLiteral(R"(\b(Bearer)\s+[^\s"',]+)"), QRegularExpression::CaseInsensitiveOption);
    // access_token=abc, "refresh_token": "abc", password: abc
    static const QRegularExpression named(
        QStringLiteral(R"(\b((?:access_token|refresh_token|id_token|token|client_secret|api_key|api_sig|)"
                       R"(password|session_key|sk|code_verifier|code_challenge)["']?\s*[:=]\s*["']?)[^\s"'&,}]+)"),
        QRegularExpression::CaseInsensitiveOption);
    // The OAuth callback: /callback?code=abc
    static const QRegularExpression callbackCode(
        QStringLiteral(R"(([?&]code=)[^\s"'&]+)"), QRegularExpression::CaseInsensitiveOption);

    message.replace(bearer, QStringLiteral("\\1 [redacted]"));
    message.replace(named, QStringLiteral("\\1[redacted]"));
    message.replace(callbackCode, QStringLiteral("\\1[redacted]"));
    return message;
}

} // namespace tempest
