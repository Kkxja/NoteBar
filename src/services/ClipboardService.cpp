#include "services/ClipboardService.h"

#include <algorithm>
#include <array>
#include <utility>

#include "services/UrlDetector.h"
#include "storage/Crypto.h"

namespace notebar {

namespace {

constexpr std::array<std::uint8_t, 8> kPngSignature = {0x89, 0x50, 0x4E, 0x47,
                                                       0x0D, 0x0A, 0x1A, 0x0A};

bool isAsciiSpace(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
}

bool isBlank(const std::string& text) {
    return std::all_of(text.begin(), text.end(), isAsciiSpace);
}

std::string trimmed(const std::string& text) {
    const auto first = std::find_if_not(text.begin(), text.end(), isAsciiSpace);
    const auto last = std::find_if_not(text.rbegin(), text.rend(), isAsciiSpace).base();
    return first < last ? std::string(first, last) : std::string();
}

// Сигнатура перевіряється тут, щоб помилку даних не плутати з помилкою диска в ImageStore.
bool hasPngSignature(const crypto::Bytes& bytes) {
    return bytes.size() >= kPngSignature.size() &&
           std::equal(kPngSignature.begin(), kPngSignature.end(), bytes.begin());
}

CaptureResult ignored(CaptureOutcome outcome) {
    return CaptureResult{outcome, std::nullopt};
}

} // namespace

ClipboardService::ClipboardService(IItemRepository& repository, ImageStore& images,
                                   ClipboardPolicy policy, Clock clock)
    : repository_(repository), images_(images), policy_(policy), clock_(std::move(clock)) {}

CaptureResult ClipboardService::handle(const ClipboardContent& content) {
    if (content.ownedByThisProcess) {
        return ignored(CaptureOutcome::IgnoredOwn);
    }
    if (content.excludedFromMonitoring) {
        return ignored(CaptureOutcome::IgnoredExcluded);
    }
    if (content.text.has_value() && !isBlank(*content.text)) {
        return saveText(*content.text);
    }
    if (content.png.has_value() && !content.png->empty()) {
        return saveImage(*content.png);
    }
    return ignored(CaptureOutcome::IgnoredEmpty);
}

CaptureResult ClipboardService::saveText(const std::string& text) {
    if (text.size() > policy_.maxTextBytes) {
        return ignored(CaptureOutcome::IgnoredTooLarge);
    }

    ClipItem item;
    const std::string stripped = trimmed(text);
    if (UrlDetector::isUrl(stripped)) {
        item.kind = ItemKind::Url;
        item.content = stripped;
    } else {
        item.kind = ItemKind::Text;
        item.content = text;
    }
    item.hash = crypto::toHex(crypto::sha256(item.content));
    return storeOrRefresh(std::move(item));
}

CaptureResult ClipboardService::saveImage(const crypto::Bytes& png) {
    if (!hasPngSignature(png)) {
        return ignored(CaptureOutcome::IgnoredUnsupported);
    }
    if (png.size() > policy_.maxImageBytes) {
        return ignored(CaptureOutcome::IgnoredTooLarge);
    }

    const StoredImage stored = images_.save(png);
    ClipItem item;
    item.kind = ItemKind::Image;
    item.imagePath = stored.fileName;
    item.hash = stored.hash;
    return storeOrRefresh(std::move(item));
}

CaptureResult ClipboardService::storeOrRefresh(ClipItem item) {
    const std::int64_t now = clock_();

    if (policy_.duplicates == DuplicatePolicy::RefreshTimestamp) {
        std::optional<ClipItem> existing = repository_.findByHash(item.hash);
        if (existing.has_value()) {
            existing->createdAt = now;
            if (!existing->pinned) {
                existing->expiresAt = expiryFor(now); // повторне копіювання продовжує життя
            }
            repository_.update(*existing);
            return CaptureResult{CaptureOutcome::Refreshed, existing->id};
        }
    }

    item.createdAt = now;
    item.expiresAt = expiryFor(now);
    const std::int64_t id = repository_.add(item);
    return CaptureResult{CaptureOutcome::Added, id};
}

std::optional<std::int64_t> ClipboardService::expiryFor(std::int64_t now) const {
    if (!policy_.unpinnedLifetimeSeconds.has_value()) {
        return std::nullopt;
    }
    return now + *policy_.unpinnedLifetimeSeconds;
}

} // namespace notebar