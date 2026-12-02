#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>

#include "models/ClipboardContent.h"

namespace notebar {

struct ClipboardWindowAccess;

// Слухає зміни буфера обміну Windows через message-only вікно і
// AddClipboardFormatListener. Вікно живе в потоці, який викликав start(), а
// повідомлення йдуть через звичайний цикл подій Qt, тож окремий потік не потрібен.
//
// Для кожної зміни будується ClipboardContent:
//  - вміст, який джерело просить не обробляти, і власні записи програми
//    повертаються лише з прапорцями, самі дані НЕ читаються;
//  - текст (CF_UNICODETEXT) переводиться в UTF-8;
//  - зображення береться із зареєстрованого формату "PNG", інакше CF_DIB
//    конвертується в PNG (потрібен Qt Gui).
//
// Якщо буфер тимчасово зайнятий іншою програмою, читання повторюється за таймером.
// Не Windows: start() повертає false, snapshot() порожній.
class ClipboardListener {
public:
    using Handler = std::function<void(const ClipboardContent&)>;
    using ErrorHandler = std::function<void(const std::string&)>;

    ClipboardListener();
    ~ClipboardListener();
    ClipboardListener(const ClipboardListener&) = delete;
    ClipboardListener& operator=(const ClipboardListener&) = delete;

    void setHandler(Handler handler) { handler_ = std::move(handler); }
    void setErrorHandler(ErrorHandler handler) { errorHandler_ = std::move(handler); }

    bool start();
    void stop();
    bool isRunning() const noexcept { return window_ != nullptr; }

    // Однократне читання поточного вмісту за тими самими правилами (для тестів).
    // nullopt, якщо буфер зайнятий.
    static std::optional<ClipboardContent> snapshot();

private:
    friend struct ClipboardWindowAccess;

    void onClipboardUpdate();
    void onRetryTimer();
    void tryCapture();
    void deliver(const ClipboardContent& content);
    void reportError(const std::string& message);

    void* window_ = nullptr; // HWND
    std::uint32_t lastSequence_ = 0;
    std::uint32_t pendingSequence_ = 0;
    int retriesLeft_ = 0;
    Handler handler_;
    ErrorHandler errorHandler_;
};

} // namespace notebar