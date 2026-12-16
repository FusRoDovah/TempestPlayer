#pragma once

#include <QString>

namespace tempest {

struct FileLoggerOptions {
    QString directory;
    qint64 maxFileBytes = 5 * 1024 * 1024;
    int maxFiles = 5; ///< Including the current file.
};

/// Sends all Qt log messages to "tempest.log" as one JSON object per line.
/// Older files are kept as "tempest.1.log", "tempest.2.log" and so on.
class FileLogger {
public:
    /// Returns false if the log file cannot be opened. The application keeps
    /// working, and messages still reach the previous message handler.
    static bool install(const FileLoggerOptions &options);
    static void uninstall();
};

} // namespace tempest
