#pragma once

#include <optional>
#include <string_view>

#include "models/ClipItem.h"

namespace notebar {

// Чи складається текст лише з пробільних символів ASCII (порожній теж).
bool isBlankText(std::string_view text) noexcept;

// Будує запис із тексту: посилання (UrlDetector) стає url і обрізається по краях,
// решта лишається text без змін. Заповнює kind, content і hash (SHA-256 вмісту).
// Решта полів (id, createdAt, pinned, expiresAt) лишаються за замовчуванням.
// nullopt для порожнього або пробільного тексту.
std::optional<ClipItem> makeTextItem(std::string_view text);

} // namespace notebar