#include "app/SingleInstance.h"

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

SingleInstance::SingleInstance() {
#ifdef _WIN32
    handle_ = CreateMutexW(nullptr, FALSE, L"Local\\NoteBar.SingleInstance");
    const DWORD error = GetLastError(); // читаємо одразу після CreateMutexW
    // Якщо mutex створити не вдалося, не блокуємо запуск.
    primary_ = (handle_ == nullptr) || (error != ERROR_ALREADY_EXISTS);
#else
    primary_ = true;
#endif
}

SingleInstance::~SingleInstance() {
#ifdef _WIN32
    if (handle_ != nullptr) {
        CloseHandle(static_cast<HANDLE>(handle_));
    }
#endif
}

} // namespace notebar