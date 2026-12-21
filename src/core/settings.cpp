#include "securitor/core/settings.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <system_error>

namespace securitor::core {

namespace {

std::string escapeValue(const std::string &in) {
    std::string out;
    out.reserve(in.size());
    for (char c : in) {
        switch (c) {
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        default: out += c; break;
        }
    }
    return out;
}

std::string unescapeValue(const std::string &in) {
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        if (in[i] == '\\' && i + 1 < in.size()) {
            char n = in[++i];
            if (n == 'n') out += '\n';
            else if (n == 'r') out += '\r';
            else out += n;
        } else {
            out += in[i];
        }
    }
    return out;
}

bool parseInt(const std::string &s, int *out) {
    if (s.empty()) return false;
    char *end = nullptr;
    long v = std::strtol(s.c_str(), &end, 10);
    if (end == s.c_str() || *end != '\0') return false;
    if (v < -100000 || v > 100000) return false;
    *out = static_cast<int>(v);
    return true;
}

bool parseBool(const std::string &s, bool *out) {
    if (s == "1" || s == "true") { *out = true; return true; }
    if (s == "0" || s == "false") { *out = false; return true; }
    return false;
}

} // namespace

bool Settings::validate(std::string *error) const {
    auto fail = [&](const char *msg) {
        if (error) *error = msg;
        return false;
    };
    if (theme != "system" && theme != "light" && theme != "dark")
        return fail("theme must be system, light, or dark");
    if (fontSize < 8 || fontSize > 48)
        return fail("fontSize must be between 8 and 48");
    if (tabSize < 1 || tabSize > 16)
        return fail("tabSize must be between 1 and 16");
    if (autoLockMinutes < 1 || autoLockMinutes > 1440)
        return fail("autoLockMinutes must be between 1 and 1440");
    if (clipboardClearSeconds < 0 || clipboardClearSeconds > 3600)
        return fail("clipboardClearSeconds must be between 0 and 3600");
    return true;
}

std::string Settings::serialize() const {
    std::ostringstream os;
    os << "theme=" << escapeValue(theme) << "\n";
    os << "fontSize=" << fontSize << "\n";
    os << "wordWrap=" << (wordWrap ? 1 : 0) << "\n";
    os << "tabSize=" << tabSize << "\n";
    os << "autoLockMinutes=" << autoLockMinutes << "\n";
    os << "clipboardClearSeconds=" << clipboardClearSeconds << "\n";
    return os.str();
}

bool Settings::deserialize(const std::string &data, Settings *out, std::string *error) {
    if (!out) {
        if (error) *error = "null output";
        return false;
    }
    Settings s;
    std::istringstream is(data);
    std::string line;
    while (std::getline(is, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto eq = line.find('=');
        if (eq == std::string::npos) {
            if (error) *error = "malformed settings line";
            return false;
        }
        std::string key = line.substr(0, eq);
        std::string val = unescapeValue(line.substr(eq + 1));
        if (key == "theme") s.theme = val;
        else if (key == "fontSize") { if (!parseInt(val, &s.fontSize)) { if (error) *error = "invalid fontSize"; return false; } }
        else if (key == "wordWrap") { if (!parseBool(val, &s.wordWrap)) { if (error) *error = "invalid wordWrap"; return false; } }
        else if (key == "tabSize") { if (!parseInt(val, &s.tabSize)) { if (error) *error = "invalid tabSize"; return false; } }
        else if (key == "autoLockMinutes") { if (!parseInt(val, &s.autoLockMinutes)) { if (error) *error = "invalid autoLockMinutes"; return false; } }
        else if (key == "clipboardClearSeconds") { if (!parseInt(val, &s.clipboardClearSeconds)) { if (error) *error = "invalid clipboardClearSeconds"; return false; } }
    }
    if (!s.validate(error)) return false;
    *out = s;
    return true;
}

SettingsStore::SettingsStore(std::string filePath) : path_(std::move(filePath)) {}

std::string SettingsStore::defaultPath() {
    if (const char *env = std::getenv("SECURITOR_CONFIG_DIR"); env && *env) {
        return (std::filesystem::path(env) / "settings.conf").string();
    }
    const char *xdg = std::getenv("XDG_CONFIG_HOME");
    std::filesystem::path base;
    if (xdg && *xdg) base = xdg;
    else {
        const char *home = std::getenv("HOME");
        base = home && *home ? std::filesystem::path(home) / ".config" : std::filesystem::path(".");
    }
    return (base / "securitor" / "settings.conf").string();
}

bool SettingsStore::load(Settings *out, std::string *error) const {
    std::ifstream in(path_, std::ios::binary);
    if (!in) {
        if (error) *error = "settings file not found";
        return false;
    }
    std::ostringstream buf;
    buf << in.rdbuf();
    return Settings::deserialize(buf.str(), out, error);
}

bool SettingsStore::save(const Settings &settings, std::string *error) const {
    if (!settings.validate(error)) return false;
    std::error_code ec;
    std::filesystem::path p(path_);
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path(), ec);
        if (ec) {
            if (error) *error = "cannot create settings directory: " + ec.message();
            return false;
        }
    }
    return writeFileAtomic(path_, settings.serialize(), error);
}

bool writeFileAtomic(const std::string &path, const std::string &data, std::string *error) {
    std::filesystem::path target(path);
    std::filesystem::path temp = target;
    temp += ".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) {
            if (error) *error = "cannot open temporary file for writing";
            return false;
        }
        out.write(data.data(), static_cast<std::streamsize>(data.size()));
        out.flush();
        if (!out) {
            if (error) *error = "write failed";
            std::error_code ec;
            std::filesystem::remove(temp, ec);
            return false;
        }
    }
    // Vault snapshots, sealed containers and settings are owner-only data.
    {
        std::error_code permEc;
        std::filesystem::permissions(
            temp,
            std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
            std::filesystem::perm_options::replace, permEc);
    }
    std::error_code ec;
    std::filesystem::rename(temp, target, ec);
    if (ec) {
        // Windows rename fails if target exists; remove then retry.
        std::error_code ec2;
        std::filesystem::remove(target, ec2);
        ec.clear();
        std::filesystem::rename(temp, target, ec);
        if (ec) {
            if (error) *error = "atomic rename failed: " + ec.message();
            std::error_code ec3;
            std::filesystem::remove(temp, ec3);
            return false;
        }
    }
    return true;
}

} // namespace securitor::core
