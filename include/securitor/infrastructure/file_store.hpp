#pragma once

#include <string>

namespace securitor::infrastructure {

class FileStore {
public:
    static bool readText(const std::string &path, std::string *out, std::string *error = nullptr);
    static bool writeTextAtomic(const std::string &path, const std::string &data, std::string *error = nullptr);
    static bool exists(const std::string &path);
    static unsigned long long sizeBytes(const std::string &path);
};

} // namespace securitor::infrastructure
