#pragma once

#include <string>

namespace securitor::core {

enum class LogLevel { Debug, Info, Warning, Error };

// Minimal diagnostic logger. Callers must never pass passwords, keys, or
// document content; log messages are metadata/operations only.
class Logger {
public:
    static bool init(const std::string &filePath, LogLevel minLevel = LogLevel::Info,
                     std::string *error = nullptr);
    static void shutdown();
    static void log(LogLevel level, const std::string &message);
    static bool enabled();
    static std::string defaultPath();

private:
    static bool writeLine(const std::string &line, std::string *error);
    static std::string format(LogLevel level, const std::string &message);
};

} // namespace securitor::core
