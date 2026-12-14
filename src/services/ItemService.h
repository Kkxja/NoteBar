#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "app/Clock.h"
#include "storage/IItemRepository.h"
#include "storage/ImageStore.h"

namespace notebar {

struct ItemPolicy {
    std::size_t maxTextBytes = 1024 * 1024;

    std::optional<std::int64_t> unpinnedLifetimeSeconds;
};

enum class TextOutcome {
    Ok,
    NotFound,
    NotEditable,
    Empty,
    TooLarge,
    InvalidTitle
};

struct AddTextResult {
    TextOutcome outcome = TextOutcome::Empty;
    std::optional<std::int64_t> id;
};

struct RemoveResult {
    bool removed = false;
    bool imageFileDeleted = false;
};

class ItemService {
public:
    ItemService(
        IItemRepository& repository,
        ImageStore& images,
        ItemPolicy policy = ItemPolicy{},
        Clock clock = &systemClockSeconds
    );

    ItemService(const ItemService&) = delete;

    ItemService& operator=(const ItemService&) = delete;

    AddTextResult addText(
        const std::string& text,
        bool pinned = false,
        const std::string& title = ""
    );

    bool pin(std::int64_t id);

    bool unpin(std::int64_t id);

    RemoveResult remove(std::int64_t id);

    TextOutcome editText(
        std::int64_t id,
        const std::string& text,
        std::optional<std::string> title = std::nullopt
    );

    bool setFolder(
        std::int64_t id,
        const std::string& folder
    );

    bool removeFolder(
        const std::string& folder,
        bool deleteNotes
    );

    void setUserId(std::int64_t userId) {
        repository_.setUserId(userId);
    }

    void setUnpinnedLifetime(
        std::optional<std::int64_t> seconds
    ) noexcept {
        policy_.unpinnedLifetimeSeconds = seconds;
    }

private:
    std::optional<std::int64_t> expiryFor(
        std::int64_t now
    ) const;

    bool releaseImage(const std::string& fileName);

    IItemRepository& repository_;
    ImageStore& images_;
    ItemPolicy policy_;
    Clock clock_;
};

}