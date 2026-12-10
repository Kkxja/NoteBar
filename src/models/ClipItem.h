#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "models/ItemKind.h"

namespace notebar {

// Один запис історії буфера. Рядки зберігаються в UTF-8.
struct ClipItem {
    std::int64_t id = 0;            // 0 — ще не збережений у базі
    ItemKind kind = ItemKind::Text;
    std::string content;            // текст або URL; порожній для зображення
    std::string imagePath;          // ім'я файлу в images\; порожній для тексту/URL
    std::string hash;               // SHA-256 у hex (дедуплікація)
    std::int64_t createdAt = 0;     // Unix-час, секунди (UTC)
    bool pinned = false;
    std::optional<std::int64_t> expiresAt; // nullopt — не спливає (закріплені)
    std::string folder;
};

inline bool operator==(const ClipItem& a, const ClipItem& b) {
    return a.id == b.id && a.kind == b.kind && a.content == b.content &&
           a.imagePath == b.imagePath && a.hash == b.hash && a.createdAt == b.createdAt &&
           a.pinned == b.pinned && a.expiresAt == b.expiresAt && a.folder == b.folder;
}

inline bool operator!=(const ClipItem& a, const ClipItem& b) {
    return !(a == b);
}

} // namespace notebar
