#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include "storage/Crypto.h"

namespace notebar {

class ImageStoreError : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct StoredImage {
    std::string hash;            // SHA-256 вмісту, hex
    std::string fileName;        // "<hash>.png" — те, що йде в ClipItem::imagePath
    bool alreadyExisted = false; // true — такий самий файл уже був (дедуплікація)
};

// Сховище PNG-файлів у каталозі images\.
// Ім'я файлу = SHA-256 вмісту, тому однакові картинки фізично зберігаються один раз.
// Перевіряється лише PNG-сигнатура; декодування картинки лишається за Qt (етап 3).
class ImageStore {
public:
    static constexpr std::size_t kDefaultMaxBytes = 10 * 1024 * 1024; // 10 МБ

    explicit ImageStore(std::filesystem::path directory, std::size_t maxBytes = kDefaultMaxBytes);

    // Зберігає PNG. Запис атомарний: спочатку тимчасовий файл, потім перейменування.
    StoredImage save(const crypto::Bytes& png);

    // nullopt — файлу немає. Для некоректного імені кидає ImageStoreError.
    std::optional<crypto::Bytes> load(std::string_view fileName) const;

    bool exists(std::string_view fileName) const;

    // true — файл видалено, false — його не було.
    bool remove(std::string_view fileName);

    // Чи збігається хеш вмісту файлу з його іменем (виявляє підміну/пошкодження).
    bool verify(std::string_view fileName) const;

    // Ім'я прийнятне, лише якщо це 64 малі hex-символи + ".png". Значення з бази
    // не можна довіряти: інакше "../..." дозволило б вийти за межі images\.
    static bool isValidFileName(std::string_view fileName) noexcept;

    // Кидає ImageStoreError для некоректного імені.
    std::filesystem::path pathFor(std::string_view fileName) const;

    const std::filesystem::path& directory() const noexcept { return directory_; }

private:
    std::filesystem::path directory_;
    std::size_t maxBytes_;
};

} // namespace notebar