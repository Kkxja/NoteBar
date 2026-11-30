#include "storage/ImageStore.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

namespace fs = std::filesystem;

namespace notebar {

namespace {

constexpr std::array<std::uint8_t, 8> kPngSignature = {0x89, 0x50, 0x4E, 0x47,
                                                       0x0D, 0x0A, 0x1A, 0x0A};
constexpr std::size_t kHashLength = 64;
constexpr std::string_view kExtension = ".png";

bool isLowerHex(char c) noexcept {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
}

bool hasPngSignature(const crypto::Bytes& bytes) {
    return bytes.size() >= kPngSignature.size() &&
           std::equal(kPngSignature.begin(), kPngSignature.end(), bytes.begin());
}

std::string hashOf(const crypto::Bytes& bytes) {
    const std::string_view view(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return crypto::toHex(crypto::sha256(view));
}

crypto::Bytes readAll(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return crypto::Bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

} // namespace

ImageStore::ImageStore(fs::path directory, std::size_t maxBytes)
    : directory_(std::move(directory)), maxBytes_(maxBytes) {}

StoredImage ImageStore::save(const crypto::Bytes& png) {
    if (png.empty()) {
        throw ImageStoreError("image is empty");
    }
    if (png.size() > maxBytes_) {
        throw ImageStoreError("image exceeds the size limit");
    }
    if (!hasPngSignature(png)) {
        throw ImageStoreError("data is not a PNG image");
    }

    StoredImage result;
    result.hash = hashOf(png);
    result.fileName = result.hash + std::string(kExtension);
    const fs::path target = directory_ / result.fileName;

    std::error_code error;
    fs::create_directories(directory_, error);
    if (error) {
        throw ImageStoreError("cannot create images directory: " + error.message());
    }

    // Дедуплікація: файл з таким хешем уже є. Розмір звіряємо, щоб відновити
    // обрізаний або пошкоджений файл, а не вважати його "вже збереженим".
    if (fs::is_regular_file(target, error)) {
        const std::uintmax_t size = fs::file_size(target, error);
        if (!error && size == png.size()) {
            result.alreadyExisted = true;
            return result;
        }
    }

    const fs::path temp = directory_ / (result.fileName + ".tmp");
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(png.data()),
                  static_cast<std::streamsize>(png.size()));
        out.flush();
        if (!out) {
            out.close();
            fs::remove(temp, error);
            throw ImageStoreError("cannot write image file");
        }
    }

    fs::remove(target, error); // лише якщо там лежав пошкоджений файл
    error.clear();
    fs::rename(temp, target, error);
    if (error) {
        const std::string message = error.message();
        fs::remove(temp, error);
        throw ImageStoreError("cannot finalize image file: " + message);
    }
    return result;
}

std::optional<crypto::Bytes> ImageStore::load(std::string_view fileName) const {
    const fs::path path = pathFor(fileName);
    std::error_code error;
    if (!fs::is_regular_file(path, error)) {
        return std::nullopt;
    }
    return readAll(path);
}

bool ImageStore::exists(std::string_view fileName) const {
    std::error_code error;
    return fs::is_regular_file(pathFor(fileName), error);
}

bool ImageStore::remove(std::string_view fileName) {
    std::error_code error;
    const bool removed = fs::remove(pathFor(fileName), error);
    if (error) {
        throw ImageStoreError("cannot remove image file: " + error.message());
    }
    return removed;
}

bool ImageStore::verify(std::string_view fileName) const {
    const std::optional<crypto::Bytes> data = load(fileName);
    if (!data.has_value()) {
        return false;
    }
    return hashOf(*data) + std::string(kExtension) == fileName;
}

bool ImageStore::isValidFileName(std::string_view fileName) noexcept {
    if (fileName.size() != kHashLength + kExtension.size()) {
        return false;
    }
    if (fileName.substr(kHashLength) != kExtension) {
        return false;
    }
    for (const char c : fileName.substr(0, kHashLength)) {
        if (!isLowerHex(c)) {
            return false;
        }
    }
    return true;
}

fs::path ImageStore::pathFor(std::string_view fileName) const {
    if (!isValidFileName(fileName)) {
        throw ImageStoreError("invalid image file name");
    }
    return directory_ / std::string(fileName);
}

} // namespace notebar