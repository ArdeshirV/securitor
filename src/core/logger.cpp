#include "securitor/core/logger.hpp"

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <mutex>

namespace securitor::core {

namespace {

std::mutex g_mutex;
std::string g_path;
LogLevel g_min = LogLevel::Info;
bool g_enabled = false;

const char *levelName(LogLevel level) {
    switch (level) {
    case LogLevel::Debug: return "DEBUG";
    case LogLevel::Info: return "INFO";
    case LogLevel::Warning: return "WARN";
    case LogLevel::Error: return "ERROR";
    }
    return "INFO";
}

std::string timestamp() {
    using namespace std::chrono;
    auto now = system_clock::now();
    std::time_t t = system_clock::to_time_t(now);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y-%m-%dT%H:%M:%S", &tm);
    return std::string(buf);
}

} // namespace

std::string Logger::defaultPath() {
    if (const char *env = std::getenv("SECURITOR_CONFIG_DIR"); env && *env) {
        return (std::filesystem::path(env) / "securitor.log").string();
    }
    const char *xdg = std::getenv("XDG_STATE_HOME");
    if (xdg && *xdg) return (std::filesystem::path(xdg) / "securitor" / "securitor.log").string();
    const char *home = std::getenv("HOME");
    if (home && *home) return (std::filesystem::path(home) / ".local" / "state" / "securitor" / "securitor.log").string();
    return "securitor.log";
}

bool Logger::init(const std::string &filePath, LogLevel minLevel, std::string *error) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (filePath.empty()) {
        if (error) *error = "empty log path";
        return false;
    }
    std::error_code ec;
    std::filesystem::path p(filePath);
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path(), ec);
        if (ec) {
            if (error) *error = "cannot create log directory: " + ec.message();
            return false;
        }
    }
    std::ofstream out(filePath, std::ios::app);
    if (!out) {
        if (error) *error = "cannot open log file";
        return false;
    }
    out.close();
    {
        std::error_code permEc;
        std::filesystem::permissions(
            filePath,
            std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
            std::filesystem::perm_options::replace, permEc);
    }
    g_path = filePath;
    g_min = minLevel;
    g_enabled = true;
    return true;
}

void Logger::shutdown() {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_enabled = false;
    g_path.clear();
}

bool Logger::enabled() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_enabled;
}

std::string Logger::format(LogLevel level, const std::string &message) {
    // Bound message size to avoid unbounded log entries.
    std::string msg = message.size() > 2048 ? message.substr(0, 2048) + "..." : message;
    for (char &c : msg) {
        if (c == '\n' || c == '\r') c = ' ';
    }
    return timestamp() + " [" + levelName(level) + "] " + msg;
}

bool Logger::writeLine(const std::string &line, std::string *error) {
    std::ofstream out(g_path, std::ios::app);
    if (!out) {
        if (error) *error = "cannot open log file";
        return false;
    }
    out << line << "\n";
    if (!out) {
        if (error) *error = "log write failed";
        return false;
    }
    return true;
}

void Logger::log(LogLevel level, const std::string &message) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_enabled) return;
    if (static_cast<int>(level) < static_cast<int>(g_min)) return;
    writeLine(format(level, message), nullptr);
}

} // namespace securitor::core
