#pragma once

#include <algorithm>
#include <map>
#include <vector>

#include "storage/IItemRepository.h"

namespace notebar::test {

// Репозиторій у пам'яті для тестів сервісів без бази. Поведінка має збігатися
// з SqliteItemRepository: це гарантують спільні контрактні тести.
class FakeItemRepository final : public IItemRepository {
public:
    std::int64_t add(const ClipItem& item) override {
        validateForStorage(item);
        ClipItem stored = item;
        stored.id = ++lastId_;
        items_.emplace(stored.id, stored);
        return stored.id;
    }

    std::optional<ClipItem> get(std::int64_t id) const override {
        const auto found = items_.find(id);
        if (found == items_.end()) {
            return std::nullopt;
        }
        return found->second;
    }

    std::vector<ClipItem> list(const ItemQuery& query) const override {
        std::vector<ClipItem> result;
        for (const auto& entry : items_) {
            if (matches(entry.second, query.filter) &&
                (!query.folder.has_value() || entry.second.folder == *query.folder) &&
                (!query.foldersOnly || !entry.second.folder.empty())) {
                result.push_back(entry.second);
            }
        }

        const bool newestFirst = query.order == SortOrder::NewestFirst;
        std::sort(result.begin(), result.end(), [&](const ClipItem& a, const ClipItem& b) {
            if (query.pinnedFirst && a.pinned != b.pinned) {
                return a.pinned;
            }
            if (a.createdAt != b.createdAt) {
                return newestFirst ? a.createdAt > b.createdAt : a.createdAt < b.createdAt;
            }
            return newestFirst ? a.id > b.id : a.id < b.id;
        });

        const std::size_t begin = std::min(query.offset, result.size());
        const std::size_t end =
            query.limit == 0 ? result.size() : std::min(begin + query.limit, result.size());
        return std::vector<ClipItem>(result.begin() + static_cast<std::ptrdiff_t>(begin),
                                     result.begin() + static_cast<std::ptrdiff_t>(end));
    }

    std::size_t count(const ItemFilter& filter) const override {
        return static_cast<std::size_t>(
            std::count_if(items_.begin(), items_.end(),
                          [&](const auto& entry) { return matches(entry.second, filter); }));
    }

    bool update(const ClipItem& item) override {
        validateForStorage(item);
        const auto found = items_.find(item.id);
        if (found == items_.end()) {
            return false;
        }
        found->second = item;
        return true;
    }

    bool pin(std::int64_t id) override {
        const auto found = items_.find(id);
        if (found == items_.end()) {
            return false;
        }
        found->second.pinned = true;
        found->second.expiresAt.reset();
        return true;
    }

    bool unpin(std::int64_t id, std::optional<std::int64_t> expiresAt) override {
        const auto found = items_.find(id);
        if (found == items_.end()) {
            return false;
        }
        found->second.pinned = false;
        found->second.expiresAt = expiresAt;
        return true;
    }

    bool remove(std::int64_t id) override { return items_.erase(id) > 0; }

    std::optional<ClipItem> findByHash(std::string_view hash) const override {
        std::optional<ClipItem> best;
        for (const auto& entry : items_) {
            const ClipItem& item = entry.second;
            if (item.hash != hash) {
                continue;
            }
            if (!best.has_value() || item.createdAt > best->createdAt ||
                (item.createdAt == best->createdAt && item.id > best->id)) {
                best = item;
            }
        }
        return best;
    }

    std::size_t countByImagePath(std::string_view imagePath) const override {
        return static_cast<std::size_t>(
            std::count_if(items_.begin(), items_.end(), [&](const auto& entry) {
                return entry.second.imagePath == imagePath;
            }));
    }

private:
    static bool matches(const ClipItem& item, const ItemFilter& filter) {
        if (filter.kind.has_value() && item.kind != *filter.kind) {
            return false;
        }
        if (filter.createdFrom.has_value() && item.createdAt < *filter.createdFrom) {
            return false;
        }
        if (filter.createdTo.has_value() && item.createdAt > *filter.createdTo) {
            return false;
        }
        if (filter.pinned.has_value() && item.pinned != *filter.pinned) {
            return false;
        }
        return true;
    }

    std::map<std::int64_t, ClipItem> items_;
    std::int64_t lastId_ = 0;
};

} // namespace notebar::test
