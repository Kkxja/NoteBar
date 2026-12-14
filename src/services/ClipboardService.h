#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "app/Clock.h"
#include "models/ClipboardContent.h"
#include "storage/IItemRepository.h"
#include "storage/ImageStore.h"

namespace notebar {

enum class DuplicatePolicy {
    RefreshTimestamp,
    KeepSeparate
};

struct ClipboardPolicy {
    std::size_t maxTextBytes = 1024 * 1024;

    std::size_t maxImageBytes =
        ImageStore::kDefaultMaxBytes;

    DuplicatePolicy duplicates =
        DuplicatePolicy::RefreshTimestamp;

    std::optional<std::int64_t> unpinnedLifetimeSeconds;
};

enum class CaptureOutcome {
    Added,
    Refreshed,
    IgnoredEmpty,
    IgnoredExcluded,
    IgnoredOwn,
    IgnoredTooLarge,
    IgnoredUnsupported
};

constexpr const char* toString(
    CaptureOutcome outcome
) noexcept {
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
    CaptureOutcome outcome =
        CaptureOutcome::IgnoredEmpty;

    std::optional<std::int64_t> itemId;
};

class ClipboardService {
public:
    ClipboardService(
        IItemRepository& repository,
        ImageStore& images,
        ClipboardPolicy policy = ClipboardPolicy{},
        Clock clock = &systemClockSeconds
    );

    ClipboardService(const ClipboardService&) = delete;

    ClipboardService& operator=(
        const ClipboardService&
    ) = delete;

    CaptureResult handle(
        const ClipboardContent& content
    );

    const ClipboardPolicy& policy() const noexcept {
        return policy_;
    }

    void setUnpinnedLifetime(
        std::optional<std::int64_t> seconds
    ) noexcept {
        policy_.unpinnedLifetimeSeconds = seconds;
    }

private:
    CaptureResult saveText(const std::string& text);

    CaptureResult saveImage(const crypto::Bytes& png);

    CaptureResult storeOrRefresh(ClipItem item);

    std::optional<std::int64_t> expiryFor(
        std::int64_t now
    ) const;

    IItemRepository& repository_;
    ImageStore& images_;
    ClipboardPolicy policy_;
    Clock clock_;
};

}