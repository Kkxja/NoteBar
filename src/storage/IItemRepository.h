#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "models/ClipItem.h"
#include "models/ItemKind.h"

namespace notebar {

// ClipItem порушує інваріанти моделі (див. validateForStorage).
class InvalidItemError : public std::invalid_argument {
    using std::invalid_argument::invalid_argument;
};

struct ItemFilter {
    std::optional<ItemKind> kind;
    std::optional<std::int64_t> createdFrom; // включно
    std::optional<std::int64_t> createdTo;   // включно
    std::optional<bool> pinned;
};

enum class SortOrder {
    NewestFirst, // created_at спадання, при рівності id спадання
    OldestFirst, // created_at зростання, при рівності id зростання
};

struct ItemQuery {
    ItemFilter filter;
    std::string searchText;
    std::optional<std::string> folder;
    bool foldersOnly = false;
    SortOrder order = SortOrder::NewestFirst;
    bool pinnedFirst = false;  // закріплені попереду, далі за `order`
    std::size_t limit = 0;     // 0 — без обмеження
    std::size_t offset = 0;
};

// Сховище записів. Реалізації: SqliteItemRepository (справжня) і фейк у тестах.
// Обидві повинні проходити однакові контрактні тести (tests/ItemRepositoryContract.h).
class IItemRepository {
public:
    IItemRepository() = default;
    IItemRepository(const IItemRepository&) = delete;
    IItemRepository& operator=(const IItemRepository&) = delete;
    virtual ~IItemRepository() = default;
    virtual void setUserId(std::int64_t) {}

    // Зберігає запис (item.id ігнорується) і повертає новий id.
    // Кидає InvalidItemError, якщо запис некоректний.
    virtual std::int64_t add(const ClipItem& item) = 0;

    virtual std::optional<ClipItem> get(std::int64_t id) const = 0;
    virtual std::vector<ClipItem> list(const ItemQuery& query) const = 0;
    virtual std::size_t count(const ItemFilter& filter) const = 0;

    // Замінює всі поля запису за item.id. false — запису з таким id немає.
    virtual bool update(const ClipItem& item) = 0;

    // Закріплення знімає термін дії. Відкріплення задає новий термін (або жодного).
    virtual bool pin(std::int64_t id) = 0;
    virtual bool unpin(std::int64_t id, std::optional<std::int64_t> expiresAt) = 0;

    // Видаляє лише рядок. Файл зображення прибирає сервіс (див. countByImagePath).
    virtual bool remove(std::int64_t id) = 0;

    // Найновіший запис із таким хешем (для дедуплікації).
    virtual std::optional<ClipItem> findByHash(std::string_view hash) const = 0;

    // Скільки записів посилається на файл зображення. Файл можна видаляти, коли 0.
    virtual std::size_t countByImagePath(std::string_view imagePath) const = 0;

    // Незакріплені записи, термін яких настав (expires_at <= now): спершу ті, що
    // спливли раніше, при рівності за id. limit = 0 означає без обмеження.
    // Типова реалізація проходить list(); SQLite перевизначає її запитом по індексу.
    virtual std::vector<ClipItem> listExpired(std::int64_t now, std::size_t limit) const;
};

inline std::vector<ClipItem> IItemRepository::listExpired(std::int64_t now,
                                                          std::size_t limit) const {
    ItemQuery query;
    query.filter.pinned = false;

    std::vector<ClipItem> expired;
    for (ClipItem& item : list(query)) {
        if (item.expiresAt.has_value() && *item.expiresAt <= now) {
            expired.push_back(std::move(item));
        }
    }
    std::sort(expired.begin(), expired.end(), [](const ClipItem& a, const ClipItem& b) {
        if (*a.expiresAt != *b.expiresAt) {
            return *a.expiresAt < *b.expiresAt;
        }
        return a.id < b.id;
    });
    if (limit != 0 && expired.size() > limit) {
        expired.resize(limit);
    }
    return expired;
}

// Перевірка інваріантів моделі. Викликається реалізаціями перед записом;
// check-обмеження в базі лишаються другим рубежем.
inline void validateForStorage(const ClipItem& item) {
    if (item.kind == ItemKind::Image) {
        if (item.imagePath.empty()) {
            throw InvalidItemError("image item requires imagePath");
        }
        if (!item.content.empty()) {
            throw InvalidItemError("image item must not have text content");
        }
    } else {
        if (item.content.empty()) {
            throw InvalidItemError("text/url item requires content");
        }
        if (!item.imagePath.empty()) {
            throw InvalidItemError("text/url item must not have imagePath");
        }
    }
    if (item.hash.empty()) {
        throw InvalidItemError("item requires hash");
    }
    if (item.createdAt < 0) {
        throw InvalidItemError("createdAt must not be negative");
    }
    if (item.pinned && item.expiresAt.has_value()) {
        throw InvalidItemError("pinned item must not have expiresAt");
    }
}

} // namespace notebar
