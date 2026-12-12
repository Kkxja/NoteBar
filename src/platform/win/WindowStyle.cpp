#include "platform/win/WindowStyle.h"

#include <QWindow>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace notebar {

void WindowStyle::applyDockStyle(QWindow* window) {
    if (window == nullptr) {
        return;
    }
    window->setFlags(dockFlags());

#ifdef _WIN32
    window->create(); // потрібен нативний дескриптор
    
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    style |= WS_EX_TOOLWINDOW;
    style &= ~static_cast<LONG_PTR>(WS_EX_APPWINDOW);
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, style);
    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
#endif
}

void WindowStyle::keepOnTop(QWindow* window) {
#ifdef _WIN32
    if (window == nullptr || window->winId() == 0) {
        return;
    }
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
#else
    static_cast<void>(window);
#endif
}

} // namespace notebar