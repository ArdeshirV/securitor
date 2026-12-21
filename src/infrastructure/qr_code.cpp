#include "securitor/infrastructure/qr_code.hpp"

#include "securitor/infrastructure/file_store.hpp"
#include "securitor/core/settings.hpp"

#include <filesystem>
#if defined(SECURITOR_HAVE_OPENCV_QR)
#include <opencv2/objdetect.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/core.hpp>
#endif

namespace securitor::infrastructure {

bool QrCode::available() {
#if defined(SECURITOR_HAVE_OPENCV_QR)
    return true;
#else
    return false;
#endif
}

std::string QrCode::unavailableReason() {
#if defined(SECURITOR_HAVE_OPENCV_QR)
    return {};
#else
    return "OpenCV QR support not available at build time (set SECURITOR_WITH_OPENCV_QR=ON)";
#endif
}

bool QrCode::encodePng(const std::string &text, const std::string &path, std::string *error) {
#if defined(SECURITOR_HAVE_OPENCV_QR)
    if (text.empty()) {
        if (error) *error = "QR text is empty";
        return false;
    }
    try {
        cv::QRCodeEncoder::Params params;
        params.version = 0; // auto
        params.correction_level = cv::QRCodeEncoder::CORRECT_LEVEL_M;
        auto encoder = cv::QRCodeEncoder::create(params);
        cv::Mat qr;
        encoder->encode(text, qr);
        if (qr.empty()) {
            if (error) *error = "QR encoding failed";
            return false;
        }
        // Scale up with quiet zone for scannability.
        cv::Mat scaled;
        cv::resize(qr, scaled, cv::Size(), 8.0, 8.0, cv::INTER_NEAREST);
        cv::Mat bordered;
        cv::copyMakeBorder(scaled, bordered, 32, 32, 32, 32, cv::BORDER_CONSTANT, cv::Scalar(255));
        std::vector<uchar> png;
        if (!cv::imencode(".png", bordered, png)) {
            if (error) *error = "PNG encoding failed";
            return false;
        }
        const std::string bytes(reinterpret_cast<const char *>(png.data()), png.size());
        std::string err;
        if (!core::writeFileAtomic(path, bytes, &err)) {
            if (error) *error = "cannot write QR image: " + err;
            return false;
        }
        return true;
    } catch (const std::exception &e) {
        if (error) *error = std::string("QR encoding error: ") + e.what();
        return false;
    }
#else
    (void)text; (void)path;
    if (error) *error = unavailableReason();
    return false;
#endif
}

bool QrCode::decodeImage(const std::string &path, std::string *text, std::string *error) {
#if defined(SECURITOR_HAVE_OPENCV_QR)
    if (!text) {
        if (error) *error = "null output";
        return false;
    }
    text->clear();
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) {
        if (error) *error = "QR image file not found";
        return false;
    }
    if (std::filesystem::file_size(path, ec) > 16 * 1024 * 1024) {
        if (error) *error = "QR image file is too large";
        return false;
    }
    try {
        cv::Mat img = cv::imread(path, cv::IMREAD_GRAYSCALE);
        if (img.empty()) {
            if (error) *error = "cannot read QR image";
            return false;
        }
        cv::QRCodeDetector detector;
        std::string data = detector.detectAndDecode(img);
        if (data.empty()) {
            if (error) *error = "no QR code found in image";
            return false;
        }
        *text = data;
        return true;
    } catch (const std::exception &e) {
        if (error) *error = std::string("QR decode error: ") + e.what();
        return false;
    }
#else
    (void)path; (void)text;
    if (error) *error = unavailableReason();
    return false;
#endif
}

} // namespace securitor::infrastructure
