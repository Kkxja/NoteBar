#pragma once

#include <cstddef>
#include <string_view>

namespace notebar {

// Консервативне визначення URL: лише те, що однозначно є посиланням.
// Приймає один "токен" без пробілів зі схемою http, https або ftp,
// або адресу, що починається з "www.". Усе інше вважається звичайним текстом.
class UrlDetector {
public:
    static constexpr std::size_t kMaxLength = 2048;

    // Пробіли по краях ігноруються.
    static bool isUrl(std::string_view text);
};

} // namespace notebar