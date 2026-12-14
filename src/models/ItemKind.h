#pragma once

#include <optional>
#include <string_view>

namespace notebar {

enum class ItemKind : int {
    Text = 0,
    Url = 1,
    Image = 2,
    File = 3,
};

constexpr int toInt(ItemKind kind) noexcept {
    return static_cast<int>(kind);
}

constexpr std::optional<ItemKind> itemKindFromInt(int value) noexcept {
    switch (value) {
    case 0:
        return ItemKind::Text;
    case 1:
        return ItemKind::Url;
    case 2:
        return ItemKind::Image;
    case 3:
        return ItemKind::File;
    default:
        return std::nullopt;
    }
}

constexpr std::string_view toString(ItemKind kind) noexcept {
    switch (kind) {
    case ItemKind::Text:
        return "text";
    case ItemKind::Url:
        return "url";
    case ItemKind::Image:
        return "image";
    case ItemKind::File:
        return "file";
    }
    return "unknown";
}

} // namespace notebar