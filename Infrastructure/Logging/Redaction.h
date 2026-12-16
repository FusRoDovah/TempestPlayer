#pragma once

#include <QString>

namespace tempest {

/// Replaces tokens, passwords and API keys in a log message with "[redacted]".
/// This is a safety net; code should still avoid logging secrets at all.
QString redactSecrets(QString message);

} // namespace tempest
