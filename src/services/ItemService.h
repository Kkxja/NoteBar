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
    std::size_t maxTextBytes = 1024 * 1024; // відкрите рішення №3
    // Термін життя для відкріплених, відредагованих і доданих вручну незакріплених
    // записів. nullopt означає, що не спливають (відкрите рішення №6).
    std::optional<std::int64_t> unpinnedLifetimeSeconds;
};

enum class TextOutcome {
    Ok,
    NotFound,    // запису з таким id немає
    NotEditable, // зображення не редагуються
    Empty,       // порожній або пробільний текст
    TooLarge,    // перевищує ліміт
};

struct AddTextResult {
    TextOutcome outcome = TextOutcome::Empty;
    std::optional<std::int64_t> id; // лише для Ok
};

struct RemoveResult {
    bool removed = false;          // запис видалено
    bool imageFileDeleted = false; // разом із ним видалено й файл зображення
};

// Дії над записами: додавання, закріплення, видалення, редагування.
// Не потокобезпечний: усі виклики мають іти з одного потоку (WriterThread).
class ItemService {
public:
    ItemService(IItemRepository& repository, ImageStore& images, ItemPolicy policy = ItemPolicy{},
                Clock clock = &systemClockSeconds);
    ItemService(const ItemService&) = delete;
    ItemService& operator=(const ItemService&) = delete;

    // Додає нотатку вручну. Дублікатів не шукає: це явна дія користувача.
    // Закріплена нотатка не має терміну, незакріплена живе за політикою.
    AddTextResult addText(const std::string& text, bool pinned = false);

    // false — запису немає.
    bool pin(std::int64_t id);

    // Відкріплює запис і задає йому термін за політикою. Уже відкріплений запис не чіпає.
    // false — запису немає.
    bool unpin(std::int64_t id);

    // Видаляє запис. Файл зображення видаляється, лише якщо на нього більше ніхто
    // не посилається. Помилка видалення файлу не скасовує видалення запису:
    // файл підбере ExpiryCollector як осиротілий.
    RemoveResult remove(std::int64_t id);

    // Змінює текст запису (тип text/url визначається заново, хеш перераховується).
    // Дата створення лишається, закріплення теж; термін незакріпленого запису
    // продовжується, бо редагування є активністю.
    TextOutcome editText(std::int64_t id, const std::string& text);
    bool setFolder(std::int64_t id, const std::string& folder);
    bool removeFolder(const std::string& folder, bool deleteNotes);
    void setUserId(std::int64_t userId) { repository_.setUserId(userId); }

private:
    std::optional<std::int64_t> expiryFor(std::int64_t now) const;
    bool releaseImage(const std::string& fileName);

    IItemRepository& repository_;
    ImageStore& images_;
    ItemPolicy policy_;
    Clock clock_;
};

} // namespace notebar
