#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace notebar {

// Знімок буфера обміну, не прив'язаний до платформи. Його будує платформний
// шар (ClipboardListener), а рішення про збереження ухвалює ClipboardService.
struct ClipboardContent {
    std::optional<std::string> text;              // UTF-8
    std::optional<std::vector<std::uint8_t>> png; // готовий PNG
    bool excludedFromMonitoring = false; // джерело просить не обробляти (менеджери паролів)
    bool ownedByThisProcess = false;     // запис зробила сама програма
};

} // namespace notebar