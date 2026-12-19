#include "securitor/infrastructure/file_store.hpp"

#include "securitor/core/settings.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace securitor::infrastructure {

bool FileStore::readText(const std::string &path, std::string *out, std::string *error) {
    if (!out) {
        if (error) *error = "null output";
        return false;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (error) *error = "cannot open file";
        return false;
    }
    std::ostringstream buf;
    buf << in.rdbuf();
    if (in.bad()) {
        if (error) *error = "read error";
        return false;
    }
    *out = buf.str();
    return true;
}

bool FileStore::writeTextAtomic(const std::string &path, const std::string &data, std::string *error) {
    std::error_code ec;
    std::filesystem::path p(path);
    if (p.has_parent_path()) {
        std::filesystem::create_directories(p.parent_path(), ec);
        if (ec) {
            if (error) *error = "cannot create directory: " + ec.message();
            return false;
        }
    }
    return core::writeFileAtomic(path, data, error);
}

bool FileStore::exists(const std::string &path) {
    std::error_code ec;
    return std::filesystem::exists(path, ec);
}

unsigned long long FileStore::sizeBytes(const std::string &path) {
    std::error_code ec;
    auto s = std::filesystem::file_size(path, ec);
    return ec ? 0ULL : static_cast<unsigned long long>(s);
}

} // namespace securitor::infrastructure
