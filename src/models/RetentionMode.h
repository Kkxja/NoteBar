#pragma once

#include <cstdint>
#include <optional>

namespace notebar {

enum class RetentionMode : int {
    OnRestart = 0,
    OneMonth = 1,
    ThreeMonths = 2,
    Never = 3
};

constexpr RetentionMode kDefaultRetentionMode =
    RetentionMode::OneMonth;

constexpr std::int64_t kSecondsPerDay = 24LL * 60 * 60;

inline RetentionMode retentionModeFromInt(int value) noexcept {
    switch (value) {
    case 0:
        return RetentionMode::OnRestart;
    case 1:
        return RetentionMode::OneMonth;
    case 2:
        return RetentionMode::ThreeMonths;
    case 3:
        return RetentionMode::Never;
    default:
        return kDefaultRetentionMode;
    }
}

inline std::optional<std::int64_t> retentionLifetime(
    RetentionMode mode
) noexcept {
    switch (mode) {
    case RetentionMode::OneMonth:
        return 30 * kSecondsPerDay;

    case RetentionMode::ThreeMonths:
        return 90 * kSecondsPerDay;

    case RetentionMode::OnRestart:
    case RetentionMode::Never:
        return std::nullopt;
    }

    return std::nullopt;
}

}