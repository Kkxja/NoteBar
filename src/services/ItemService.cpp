#include "services/ItemService.h"

#include <utility>

#include "models/NoteTitle.h"
#include "services/TextItem.h"

namespace notebar {

ItemService::ItemService(
    IItemRepository& repository,
    ImageStore& images,
    ItemPolicy policy,
    Clock clock
)
    : repository_(repository),
      images_(images),
      policy_(policy),
      clock_(std::move(clock)) {}

AddTextResult ItemService::addText(
    const std::string& text,
    bool pinned,
    const std::string& title
) {
    const QString normalizedTitle =
        normalizeTitle(QString::fromStdString(title));

    if (!isValidTitle(normalizedTitle)) {
        return AddTextResult{
            TextOutcome::InvalidTitle,
            std::nullopt
        };
    }

    if (isBlankText(text)) {
        return AddTextResult{
            TextOutcome::Empty,
            std::nullopt
        };
    }

    if (text.size() > policy_.maxTextBytes) {
        return AddTextResult{
            TextOutcome::TooLarge,
            std::nullopt
        };
    }

    std::optional<ClipItem> item = makeTextItem(text);

    if (!item.has_value()) {
        return AddTextResult{
            TextOutcome::Empty,
            std::nullopt
        };
    }

    const std::int64_t now = clock_();

    item->createdAt = now;
    item->pinned = pinned;
    item->title = normalizedTitle.toUtf8().toStdString();

    if (!pinned) {
        item->expiresAt = expiryFor(now);
    }

    const std::int64_t id = repository_.add(*item);

    return AddTextResult{
        TextOutcome::Ok,
        id
    };
}

bool ItemService::pin(std::int64_t id) {
    return repository_.pin(id);
}

bool ItemService::unpin(std::int64_t id) {
    const std::optional<ClipItem> item =
        repository_.get(id);

    if (!item.has_value()) {
        return false;
    }

    if (!item->pinned) {
        return true;
    }

    return repository_.unpin(
        id,
        expiryFor(clock_())
    );
}

RemoveResult ItemService::remove(std::int64_t id) {
    RemoveResult result;

    const std::optional<ClipItem> item =
        repository_.get(id);

    if (!item.has_value()) {
        return result;
    }

    result.removed = repository_.remove(id);

    if (result.removed && item->kind == ItemKind::Image) {
        result.imageFileDeleted =
            releaseImage(item->imagePath);
    }

    return result;
}

TextOutcome ItemService::editText(
    std::int64_t id,
    const std::string& text,
    std::optional<std::string> title
) {
    std::optional<ClipItem> item = repository_.get(id);

    if (!item.has_value()) {
        return TextOutcome::NotFound;
    }

    if (item->kind == ItemKind::Image) {
        return TextOutcome::NotEditable;
    }

    if (isBlankText(text)) {
        return TextOutcome::Empty;
    }

    if (text.size() > policy_.maxTextBytes) {
        return TextOutcome::TooLarge;
    }

    if (title.has_value()) {
        const QString normalizedTitle =
            normalizeTitle(
                QString::fromStdString(*title)
            );

        if (!isValidTitle(normalizedTitle)) {
            return TextOutcome::InvalidTitle;
        }

        item->title =
            normalizedTitle.toUtf8().toStdString();
    }

    std::optional<ClipItem> draft = makeTextItem(text);

    if (!draft.has_value()) {
        return TextOutcome::Empty;
    }

    item->kind = draft->kind;
    item->content = std::move(draft->content);
    item->hash = std::move(draft->hash);

    if (!item->pinned) {
        item->expiresAt = expiryFor(clock_());
    }

    return repository_.update(*item)
        ? TextOutcome::Ok
        : TextOutcome::NotFound;
}

bool ItemService::setFolder(
    std::int64_t id,
    const std::string& folder
) {
    if (
        folder.size() > 128 ||
        folder.find_first_of("\\/\r\n\t") != std::string::npos
    ) {
        return false;
    }

    std::optional<ClipItem> item = repository_.get(id);

    if (!item.has_value()) {
        return false;
    }

    item->folder = folder;

    return repository_.update(*item);
}

bool ItemService::removeFolder(
    const std::string& folder,
    bool deleteNotes
) {
    if (folder.empty()) {
        return false;
    }

    ItemQuery query;
    query.folder = folder;

    const auto items = repository_.list(query);

    bool success = true;

    for (const ClipItem& item : items) {
        if (deleteNotes) {
            if (!remove(item.id).removed) {
                success = false;
            }
        } else {
            if (!setFolder(item.id, "")) {
                success = false;
            }
        }
    }

    return success;
}

std::optional<std::int64_t> ItemService::expiryFor(
    std::int64_t now
) const {
    if (!policy_.unpinnedLifetimeSeconds.has_value()) {
        return std::nullopt;
    }

    return now + *policy_.unpinnedLifetimeSeconds;
}

bool ItemService::releaseImage(
    const std::string& fileName
) {
    if (repository_.countByImagePath(fileName) != 0) {
        return false;
    }

    try {
        return images_.remove(fileName);
    } catch (const ImageStoreError&) {
        return false;
    }
}

}