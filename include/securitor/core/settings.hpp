#pragma once

#include <string>
#include <vector>

namespace securitor::core {

inline constexpr const char *kAppName = "Securitor";
inline constexpr const char *kAppVersion = "0.1.0";

struct Settings {
    std::string theme = "system"; // system | light | dark
    int fontSize = 14;
    bool wordWrap = true;
    int tabSize = 4;
    int autoLockMinutes = 10;
    int clipboardClearSeconds = 30;

    bool validate(std::string *error = nullptr) const;
    std::string serialize() const;
    static bool deserialize(const std::string &data, Settings *out, std::string *error = nullptr);
};

class SettingsStore {
public:
    explicit SettingsStore(std::string filePath);
    static std::string defaultPath();

    bool load(Settings *out, std::string *error = nullptr) const;
    bool save(const Settings &settings, std::string *error = nullptr) const;
    const std::string &path() const { return path_; }

private:
    std::string path_;
};

bool writeFileAtomic(const std::string &path, const std::string &data, std::string *error);

} // namespace securitor::core
