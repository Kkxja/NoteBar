#pragma once

#include <atomic>

#include "models/RetentionMode.h"
#include "storage/Database.h"
#include "storage/IItemRepository.h"

namespace notebar {

class SqliteItemRepository final : public IItemRepository {
public:
    explicit SqliteItemRepository(
        Database& db,
        std::int64_t userId = 1
    ) noexcept
        : db_(db), userId_(userId) {}

    void setUserId(std::int64_t userId) override {
        userId_.store(userId);
    }

    std::int64_t add(const ClipItem& item) override;

    std::optional<ClipItem> get(
        std::int64_t id
    ) const override;

    std::vector<ClipItem> list(
        const ItemQuery& query
    ) const override;

    std::size_t count(
        const ItemFilter& filter
    ) const override;

    bool update(const ClipItem& item) override;

    bool pin(std::int64_t id) override;

    bool unpin(
        std::int64_t id,
        std::optional<std::int64_t> expiresAt
    ) override;

    bool remove(std::int64_t id) override;

    std::optional<ClipItem> findByHash(
        std::string_view hash
    ) const override;

    std::size_t countByImagePath(
        std::string_view imagePath
    ) const override;

    std::vector<ClipItem> listExpired(
        std::int64_t now,
        std::size_t limit
    ) const override;

    RetentionMode retentionMode(
        std::int64_t userId
    ) const;

    void updateRetention(
        std::int64_t userId,
        RetentionMode mode
    );

    std::size_t removeAllExpired(std::int64_t now);

    std::size_t removeRestartItems();

private:
    Database& db_;
    std::atomic<std::int64_t> userId_;
};

}