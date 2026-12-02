#include "services/TextItem.h"

#include <string>

#include "services/UrlDetector.h"
#include "storage/Crypto.h"

namespace notebar {

namespace {

constexpr std::string_view kWhitespace = " \t\r\n\v\f";

} // namespace

bool isBlankText(std::string_view text) noexcept {
    return text.find_first_not_of(kWhitespace) == std::string_view::npos;
}

std::optional<ClipItem> makeTextItem(std::string_view text) {
    const std::size_t first = text.find_first_not_of(kWhitespace);
    if (first == std::string_view::npos) {
        return std::nullopt;
    }
    const std::size_t last = text.find_last_not_of(kWhitespace);
    const std::string_view stripped = text.substr(first, last - first + 1);

    ClipItem item;
    if (UrlDetector::isUrl(stripped)) {
        item.kind = ItemKind::Url;
        item.content = std::string(stripped);
    } else {
        item.kind = ItemKind::Text;
        item.content = std::string(text);
    }
    item.hash = crypto::toHex(crypto::sha256(item.content));
    return item;
}

} // namespace notebar