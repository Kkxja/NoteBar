#pragma once

#include <chrono>
#include <cstdint>
#include <functional>

namespace notebar {

// Джерело часу (Unix-секунди). У тестах підставляється власне.
using Clock = std::function<std::int64_t()>;

inline std::int64_t systemClockSeconds() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

} // namespace notebar