#pragma once

#include <string>

namespace securitor::infrastructure {

// Optional QR code helper for pairing payloads (OpenCV objdetect/imgcodecs when
// available at build time). Reports unavailability honestly otherwise.
class QrCode {
public:
    static bool available();
    static std::string unavailableReason();
    // Render `text` as a PNG QR code at `path` (owner-only permissions).
    static bool encodePng(const std::string &text, const std::string &path,
                          std::string *error = nullptr);
    // Decode the first QR code found in an image file.
    static bool decodeImage(const std::string &path, std::string *text,
                            std::string *error = nullptr);
};

} // namespace securitor::infrastructure
