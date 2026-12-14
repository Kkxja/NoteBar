#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "models/ItemKind.h"

namespace notebar {

struct ClipItem {
    std::int64_t id = 0;
    ItemKind kind = ItemKind::Text;
    std::string content;
    std::string imagePath;
    std::string hash;
    std::int64_t createdAt = 0;
    bool pinned = false;
    std::optional<std::int64_t> expiresAt;
    std::string folder;
    std::string title;
};

inline bool operator==(const ClipItem& a, const ClipItem& b) {
    return a.id == b.id &&
           a.kind == b.kind &&
           a.content == b.content &&
           a.imagePath == b.imagePath &&
           a.hash == b.hash &&
           a.createdAt == b.createdAt &&
           a.pinned == b.pinned &&
           a.expiresAt == b.expiresAt &&
           a.folder == b.folder &&
           a.title == b.title;
}

inline bool operator!=(const ClipItem& a, const ClipItem& b) {
    return !(a == b);
}

}