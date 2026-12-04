#pragma once

#include <Qt>

class QWindow;

namespace notebar {

// Стиль вікна панелі: без рамки, поверх інших вікон, без кнопки на панелі завдань.
class WindowStyle {
public:
    static constexpr Qt::WindowFlags dockFlags() noexcept {
        return Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint;
    }

    // Виставляє прапорці й створює нативне вікно. Викликати до першого show().
    // Windows: додатково гарантує WS_EX_TOOLWINDOW (без кнопки на панелі завдань і в Alt+Tab)
    // і режим topmost.
    static void applyDockStyle(QWindow* window);

    // Windows: знову піднімає вікно над іншими topmost-вікнами без активації. Інші системи:
    // нічого не робить. Безпечний для nullptr.
    static void keepOnTop(QWindow* window);
};

} // namespace notebar