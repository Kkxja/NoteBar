#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "app/Clock.h"
#include "models/ClipboardContent.h"
#include "storage/IItemRepository.h"
#include "storage/ImageStore.h"

namespace notebar {

// Що робити, коли в буфер потрапив уже збережений вміст (відкрите рішення №4).
enum class DuplicatePolicy {
    RefreshTimestamp, // оновити дату існуючого запису (він піднімається нагору)
    KeepSeparate,     // додати ще один запис
};

struct ClipboardPolicy {
    std::size_t maxTextBytes = 1024 * 1024;                     // відкрите рішення №3
    std::size_t maxImageBytes = ImageStore::kDefaultMaxBytes;   // відкрите рішення №3
    DuplicatePolicy duplicates = DuplicatePolicy::RefreshTimestamp;
    // Скільки живе незакріплений запис. nullopt означає, що не спливає
    // (відкрите рішення №6; прибирає їх ExpiryCollector на етапі 4).
    std::optional<std::int64_t> unpinnedLifetimeSeconds;
};

enum class CaptureOutcome {
    Added,              // створено новий запис
    Refreshed,          // оновлено дату існуючого запису
    IgnoredEmpty,       // нема що зберігати
    IgnoredExcluded,    // джерело просить не обробляти вміст
    IgnoredOwn,         // запис зробила сама програма
    IgnoredTooLarge,    // перевищує ліміт
    IgnoredUnsupported, // дані не є коректним PNG
};

constexpr const char* toString(CaptureOutcome outcome) noexcept {
    switch (outcome) {
    case CaptureOutcome::Added:
        return "added";
    case CaptureOutcome::Refreshed:
        return "refreshed";
    case CaptureOutcome::IgnoredEmpty:
        return "ignored (empty)";
    case CaptureOutcome::IgnoredExcluded:
        return "ignored (excluded by source)";
    case CaptureOutcome::IgnoredOwn:
        return "ignored (own write)";
    case CaptureOutcome::IgnoredTooLarge:
        return "ignored (too large)";
    case CaptureOutcome::IgnoredUnsupported:
        return "ignored (unsupported data)";
    }
    return "unknown";
}

struct CaptureResult {
    CaptureOutcome outcome = CaptureOutcome::IgnoredEmpty;
    std::optional<std::int64_t> itemId; // для Added і Refreshed
};

// Вирішує, що з вмісту буфера варто зберегти, і зберігає. Не залежить від Win32.
//
// Правила:
//  1. власні записи і вміст, який джерело просить не обробляти, ігноруються;
//  2. текст має перевагу над зображенням (Excel і Word кладуть у буфер ще й малюнок);
//  3. текст-посилання зберігається як url (обрізаний), решта як text;
//  4. порожній, задовгий і некоректний вміст ігнорується;
//  5. дублікати обробляються за ClipboardPolicy::duplicates.
//
// Кидає винятки сховища. Якщо зображення вже збережене, а запис додати не вдалося,
// файл лишається без запису (його прибере збирач на етапі 4).
class ClipboardService {
public:
    ClipboardService(IItemRepository& repository, ImageStore& images,
                     ClipboardPolicy policy = ClipboardPolicy{},
                     Clock clock = &systemClockSeconds);
    ClipboardService(const ClipboardService&) = delete;
    ClipboardService& operator=(const ClipboardService&) = delete;

    CaptureResult handle(const ClipboardContent& content);

    const ClipboardPolicy& policy() const noexcept { return policy_; }

private:
    CaptureResult saveText(const std::string& text);
    CaptureResult saveImage(const crypto::Bytes& png);
    CaptureResult storeOrRefresh(ClipItem item);
    std::optional<std::int64_t> expiryFor(std::int64_t now) const;

    IItemRepository& repository_;
    ImageStore& images_;
    ClipboardPolicy policy_;
    Clock clock_;
};

} // namespace notebar