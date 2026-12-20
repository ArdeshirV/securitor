#include "securitor/core/settings_store_sqlite.hpp"

#include <cstdlib>
#include <string>

namespace securitor::core {

SettingsStoreSqlite::SettingsStoreSqlite(std::string dbPath)
    : ownDb_(std::move(dbPath)), db_(&ownDb_) {}

SettingsStoreSqlite::SettingsStoreSqlite(Database *shared) : db_(shared) {}

SettingsStoreSqlite::~SettingsStoreSqlite() = default;

bool SettingsStoreSqlite::initialize(std::string *error) {
    if (initialized_) return true;
    if (!db_->isOpen() && !db_->open(error)) return false;

    std::string schema = R"(
        CREATE TABLE IF NOT EXISTS settings (
            key TEXT PRIMARY KEY,
            value TEXT NOT NULL
        );
    )";
    if (!db_->exec(schema, error)) return false;

    initialized_ = true;
    return true;
}

bool SettingsStoreSqlite::load(Settings *out, std::string *error) const {
    if (!out) {
        if (error) *error = "null output";
        return false;
    }
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return false;
    }
    auto stmt = db_->prepare("SELECT key, value FROM settings;", error);
    bool first = stmt.step(error);
    if (!first) {
        if (stmt.hasError()) {
            if (error && error->empty()) *error = stmt.lastError();
            return false; // SQL execution failure, not an empty store
        }
        // SQLITE_DONE with no rows: empty store, use defaults.
        *out = Settings{};
        return true;
    }

    Settings s;
    auto parseStrictInt = [&](const std::string &value, int *dst) -> bool {
        if (value.empty()) return false;
        char *end = nullptr;
        long v = std::strtol(value.c_str(), &end, 10);
        if (end == value.c_str() || *end != '\0') return false;
        *dst = static_cast<int>(v);
        return true;
    };
    do {
        std::string key = stmt.getText(0);
        std::string value = stmt.getText(1);
        if (key == "theme") s.theme = value;
        else if (key == "fontSize") { if (!parseStrictInt(value, &s.fontSize)) { if (error) *error = "corrupt stored fontSize"; return false; } }
        else if (key == "wordWrap") s.wordWrap = value == "1";
        else if (key == "tabSize") { if (!parseStrictInt(value, &s.tabSize)) { if (error) *error = "corrupt stored tabSize"; return false; } }
        else if (key == "autoLockMinutes") { if (!parseStrictInt(value, &s.autoLockMinutes)) { if (error) *error = "corrupt stored autoLockMinutes"; return false; } }
        else if (key == "clipboardClearSeconds") { if (!parseStrictInt(value, &s.clipboardClearSeconds)) { if (error) *error = "corrupt stored clipboardClearSeconds"; return false; } }
    } while (stmt.step(error));

    if (stmt.hasError()) {
        if (error && error->empty()) *error = stmt.lastError();
        return false;
    }
    if (!s.validate(error)) return false;
    *out = s;
    return true;
}

bool SettingsStoreSqlite::save(const Settings &settings, std::string *error) const {
    if (!settings.validate(error)) return false;
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return false;
    }

    if (!db_->beginTransaction(error)) return false;
    bool ok = true;
    auto upsert = [&](const std::string &key, const std::string &value) {
        if (!ok) return;
        auto stmt = db_->prepare(
            "INSERT INTO settings(key, value) VALUES(?, ?) "
            "ON CONFLICT(key) DO UPDATE SET value=excluded.value;", error);
        if (!stmt.bind(1, key) || !stmt.bind(2, value)) {
            ok = false;
            return;
        }
        stmt.step(error);
        if (!stmt.lastStepSuccess()) ok = false;
    };
    upsert("theme", settings.theme);
    upsert("fontSize", std::to_string(settings.fontSize));
    upsert("wordWrap", settings.wordWrap ? "1" : "0");
    upsert("tabSize", std::to_string(settings.tabSize));
    upsert("autoLockMinutes", std::to_string(settings.autoLockMinutes));
    upsert("clipboardClearSeconds", std::to_string(settings.clipboardClearSeconds));

    if (ok) {
        if (!db_->commit(error)) ok = false;
    } else {
        db_->rollback(nullptr);
    }
    return ok;
}

} // namespace securitor::core
