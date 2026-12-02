#include "platform/win/ClipboardListener.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <exception>
#include <vector>

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <QBuffer>
#include <QByteArray>
#include <QImage>

namespace notebar {

namespace {

constexpr wchar_t kWindowClass[] = L"NoteBar.ClipboardListener";
constexpr UINT_PTR kRetryTimerId = 1;
constexpr UINT kRetryIntervalMs = 40;
constexpr int kMaxRetries = 12;

// Жорсткі межі читання, щоб величезний вміст не з'їв пам'ять. Облік лімітів
// збереження робить ClipboardService; тут лише захист.
constexpr SIZE_T kMaxTextBytes = 16 * 1024 * 1024; // UTF-16
constexpr SIZE_T kMaxImageBytes = 64 * 1024 * 1024;

using Bytes = std::vector<std::uint8_t>;

// RAII для OpenClipboard/CloseClipboard.
class ClipboardLock {
public:
    explicit ClipboardLock(HWND opener) : open_(OpenClipboard(opener) != FALSE) {}
    ~ClipboardLock() {
        if (open_) {
            CloseClipboard();
        }
    }
    ClipboardLock(const ClipboardLock&) = delete;
    ClipboardLock& operator=(const ClipboardLock&) = delete;

    bool isOpen() const noexcept { return open_; }

private:
    bool open_;
};

// RAII для GlobalLock/GlobalUnlock над даними з буфера.
class GlobalLockGuard {
public:
    explicit GlobalLockGuard(HANDLE handle)
        : handle_(handle), data_(handle != nullptr ? GlobalLock(handle) : nullptr) {}
    ~GlobalLockGuard() {
        if (data_ != nullptr) {
            GlobalUnlock(handle_);
        }
    }
    GlobalLockGuard(const GlobalLockGuard&) = delete;
    GlobalLockGuard& operator=(const GlobalLockGuard&) = delete;

    const void* data() const noexcept { return data_; }
    SIZE_T size() const noexcept { return data_ != nullptr ? GlobalSize(handle_) : 0; }

private:
    HANDLE handle_;
    void* data_;
};

bool isOwnedByThisProcess() {
    const HWND owner = GetClipboardOwner();
    if (owner == nullptr) {
        return false;
    }
    DWORD processId = 0;
    GetWindowThreadProcessId(owner, &processId);
    return processId == GetCurrentProcessId();
}

bool formatAvailable(const wchar_t* name) {
    const UINT format = RegisterClipboardFormatW(name);
    return format != 0 && IsClipboardFormatAvailable(format) != FALSE;
}

// Буфер має бути відкритий. Менеджери паролів позначають чутливі дані:
//  - ExcludeClipboardContentFromMonitorProcessing: достатньо наявності формату;
//  - "Clipboard Viewer Ignore": старіший варіант того самого сигналу;
//  - CanIncludeInClipboardHistory = 0: не додавати в історію.
bool isExcluded() {
    static constexpr const wchar_t* kPresenceFormats[] = {
        L"ExcludeClipboardContentFromMonitorProcessing", L"Clipboard Viewer Ignore"};
    for (const wchar_t* name : kPresenceFormats) {
        if (formatAvailable(name)) {
            return true;
        }
    }

    const UINT history = RegisterClipboardFormatW(L"CanIncludeInClipboardHistory");
    if (history != 0 && IsClipboardFormatAvailable(history) != FALSE) {
        const GlobalLockGuard lock(GetClipboardData(history));
        if (lock.data() != nullptr && lock.size() >= sizeof(DWORD)) {
            DWORD value = 1;
            std::memcpy(&value, lock.data(), sizeof(value));
            if (value == 0) {
                return true;
            }
        }
    }
    return false;
}

bool isBlankText(const std::string& text) {
    return text.find_first_not_of(" \t\r\n\v\f") == std::string::npos;
}

std::optional<std::string> readText() {
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT)) {
        return std::nullopt;
    }
    const GlobalLockGuard lock(GetClipboardData(CF_UNICODETEXT));
    if (lock.data() == nullptr || lock.size() > kMaxTextBytes) {
        return std::nullopt;
    }

    const auto* wide = static_cast<const wchar_t*>(lock.data());
    const std::size_t capacity = lock.size() / sizeof(wchar_t);
    std::size_t length = 0;
    while (length < capacity && wide[length] != L'\0') {
        ++length;
    }
    if (length == 0) {
        return std::string();
    }

    const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide, static_cast<int>(length), nullptr, 0,
                                          nullptr, nullptr);
    if (bytes <= 0) {
        return std::nullopt;
    }
    std::string utf8(static_cast<std::size_t>(bytes), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide, static_cast<int>(length), utf8.data(), bytes, nullptr,
                        nullptr);
    return utf8;
}

// GlobalSize може бути більшим за дані. Обрізаємо PNG по чанку IEND, щоб ті самі
// пікселі завжди давали той самий хеш незалежно від програми-джерела.
std::optional<Bytes> trimmedPng(Bytes bytes) {
    static constexpr std::array<std::uint8_t, 8> kSignature = {0x89, 0x50, 0x4E, 0x47,
                                                               0x0D, 0x0A, 0x1A, 0x0A};
    static constexpr std::array<std::uint8_t, 4> kIend = {'I', 'E', 'N', 'D'};

    if (bytes.size() < kSignature.size() ||
        !std::equal(kSignature.begin(), kSignature.end(), bytes.begin())) {
        return std::nullopt;
    }
    const auto found = std::find_end(bytes.begin(), bytes.end(), kIend.begin(), kIend.end());
    if (found != bytes.end()) {
        const std::size_t end = static_cast<std::size_t>(found - bytes.begin()) + 8; // "IEND" + CRC
        if (end <= bytes.size()) {
            bytes.resize(end);
        }
    }
    return bytes;
}

std::optional<Bytes> readRegisteredPng() {
    const UINT format = RegisterClipboardFormatW(L"PNG");
    if (format == 0 || !IsClipboardFormatAvailable(format)) {
        return std::nullopt;
    }
    const GlobalLockGuard lock(GetClipboardData(format));
    if (lock.data() == nullptr || lock.size() == 0 || lock.size() > kMaxImageBytes) {
        return std::nullopt;
    }
    const auto* data = static_cast<const std::uint8_t*>(lock.data());
    return trimmedPng(Bytes(data, data + lock.size()));
}

// CF_DIB: BITMAPINFOHEADER + палітра + пікселі. Додаємо файловий заголовок BMP
// і віддаємо Qt, який перекодовує зображення в PNG.
std::optional<Bytes> readDibAsPng() {
    if (!IsClipboardFormatAvailable(CF_DIB)) {
        return std::nullopt;
    }
    const GlobalLockGuard lock(GetClipboardData(CF_DIB));
    if (lock.data() == nullptr || lock.size() < sizeof(BITMAPINFOHEADER) ||
        lock.size() > kMaxImageBytes) {
        return std::nullopt;
    }

    BITMAPINFOHEADER header;
    std::memcpy(&header, lock.data(), sizeof(header));
    if (header.biSize < sizeof(BITMAPINFOHEADER)) {
        return std::nullopt; // старий формат BITMAPCOREHEADER не підтримуємо
    }

    DWORD offset = static_cast<DWORD>(sizeof(BITMAPFILEHEADER)) + header.biSize;
    if (header.biBitCount <= 8) {
        offset += (header.biClrUsed != 0 ? header.biClrUsed : (1U << header.biBitCount)) * 4U;
    } else {
        offset += header.biClrUsed * 4U;
    }
    if (header.biCompression == BI_BITFIELDS && header.biSize == sizeof(BITMAPINFOHEADER)) {
        offset += 3U * sizeof(DWORD); // маски кольорів
    }
    if (offset > sizeof(BITMAPFILEHEADER) + lock.size()) {
        return std::nullopt;
    }

    BITMAPFILEHEADER fileHeader{};
    fileHeader.bfType = 0x4D42; // "BM"
    fileHeader.bfSize = static_cast<DWORD>(sizeof(fileHeader) + lock.size());
    fileHeader.bfOffBits = offset;

    Bytes bmp(sizeof(fileHeader) + lock.size());
    std::memcpy(bmp.data(), &fileHeader, sizeof(fileHeader));
    std::memcpy(bmp.data() + sizeof(fileHeader), lock.data(), lock.size());

    QImage image;
    const QByteArray raw(reinterpret_cast<const char*>(bmp.data()),
                         static_cast<qsizetype>(bmp.size()));
    if (!image.loadFromData(raw, "BMP")) {
        return std::nullopt;
    }

    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG")) {
        return std::nullopt;
    }
    const auto* data = reinterpret_cast<const std::uint8_t*>(png.constData());
    return Bytes(data, data + static_cast<std::size_t>(png.size()));
}

// Читає буфер за один захід. nullopt означає, що буфер зайнятий іншою програмою.
std::optional<ClipboardContent> capture(HWND opener) {
    ClipboardContent content;
    content.ownedByThisProcess = isOwnedByThisProcess();

    const ClipboardLock lock(opener);
    if (!lock.isOpen()) {
        return std::nullopt;
    }

    content.excludedFromMonitoring = isExcluded();
    if (content.ownedByThisProcess || content.excludedFromMonitoring) {
        return content; // дані не читаємо взагалі
    }

    content.text = readText();
    const bool hasUsableText = content.text.has_value() && !isBlankText(*content.text);
    if (!hasUsableText) {
        // Текст має перевагу, тому дороге читання картинки потрібне лише без нього.
        content.png = readRegisteredPng();
        if (!content.png.has_value()) {
            content.png = readDibAsPng();
        }
    }
    return content;
}

} // namespace

struct ClipboardWindowAccess {
    static bool registerClass(HINSTANCE instance) {
        WNDCLASSEXW existing{};
        if (GetClassInfoExW(instance, kWindowClass, &existing) != FALSE) {
            return true;
        }
        WNDCLASSEXW windowClass{};
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = &ClipboardWindowAccess::proc;
        windowClass.hInstance = instance;
        windowClass.lpszClassName = kWindowClass;
        return RegisterClassExW(&windowClass) != 0;
    }

    static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
        if (message == WM_NCCREATE) {
            const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                              reinterpret_cast<LONG_PTR>(create->lpCreateParams));
            return DefWindowProcW(hwnd, message, wParam, lParam);
        }
        auto* self = reinterpret_cast<ClipboardListener*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (self != nullptr) {
            if (message == WM_CLIPBOARDUPDATE) {
                self->onClipboardUpdate();
                return 0;
            }
            if (message == WM_TIMER && wParam == kRetryTimerId) {
                self->onRetryTimer();
                return 0;
            }
        }
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
};

ClipboardListener::ClipboardListener() = default;

ClipboardListener::~ClipboardListener() {
    stop();
}

bool ClipboardListener::start() {
    if (window_ != nullptr) {
        return true;
    }
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    if (!ClipboardWindowAccess::registerClass(instance)) {
        return false;
    }

    // HWND_MESSAGE: вікно без зовнішнього вигляду, лише для повідомлень.
    const HWND hwnd = CreateWindowExW(0, kWindowClass, L"NoteBar clipboard listener", 0, 0, 0, 0, 0,
                                      HWND_MESSAGE, nullptr, instance, this);
    if (hwnd == nullptr) {
        return false;
    }
    if (AddClipboardFormatListener(hwnd) == FALSE) {
        DestroyWindow(hwnd);
        return false;
    }

    window_ = hwnd;
    lastSequence_ = GetClipboardSequenceNumber(); // те, що було в буфері до запуску, не чіпаємо
    return true;
}

void ClipboardListener::stop() {
    if (window_ == nullptr) {
        return;
    }
    const HWND hwnd = static_cast<HWND>(window_);
    window_ = nullptr;
    RemoveClipboardFormatListener(hwnd);
    KillTimer(hwnd, kRetryTimerId);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
    DestroyWindow(hwnd);
}

std::optional<ClipboardContent> ClipboardListener::snapshot() {
    for (int attempt = 0; attempt < 5; ++attempt) {
        std::optional<ClipboardContent> content = capture(nullptr);
        if (content.has_value()) {
            return content;
        }
        Sleep(20);
    }
    return std::nullopt;
}

void ClipboardListener::onClipboardUpdate() {
    const std::uint32_t sequence = GetClipboardSequenceNumber();
    if (sequence == lastSequence_) {
        return; // повторне сповіщення про ту саму зміну
    }
    pendingSequence_ = sequence;
    retriesLeft_ = kMaxRetries;
    tryCapture();
}

void ClipboardListener::onRetryTimer() {
    tryCapture();
}

void ClipboardListener::tryCapture() {
    const HWND hwnd = static_cast<HWND>(window_);

    std::optional<ClipboardContent> content;
    try {
        content = capture(hwnd);
    } catch (const std::exception& e) {
        KillTimer(hwnd, kRetryTimerId);
        reportError(e.what());
        return;
    }

    if (!content.has_value()) { // буфер зайнятий: пробуємо ще, не блокуючи потік
        if (retriesLeft_ > 0) {
            --retriesLeft_;
            SetTimer(hwnd, kRetryTimerId, kRetryIntervalMs, nullptr);
        } else {
            KillTimer(hwnd, kRetryTimerId);
            reportError("clipboard is busy, change skipped");
        }
        return;
    }

    KillTimer(hwnd, kRetryTimerId);
    lastSequence_ = pendingSequence_;
    deliver(*content);
}

void ClipboardListener::deliver(const ClipboardContent& content) {
    if (!handler_) {
        return;
    }
    // Виняток не повинен пройти крізь віконну процедуру Win32.
    try {
        handler_(content);
    } catch (const std::exception& e) {
        reportError(e.what());
    } catch (...) {
        reportError("unknown error while handling a clipboard change");
    }
}

void ClipboardListener::reportError(const std::string& message) {
    if (!errorHandler_) {
        return;
    }
    try {
        errorHandler_(message);
    } catch (...) {
    }
}

} // namespace notebar

#else // не Windows: заглушки, щоб ядро збиралося в WSL/Linux

namespace notebar {

ClipboardListener::ClipboardListener() = default;
ClipboardListener::~ClipboardListener() = default;

bool ClipboardListener::start() {
    return false;
}

void ClipboardListener::stop() {}

std::optional<ClipboardContent> ClipboardListener::snapshot() {
    return std::nullopt;
}

} // namespace notebar

#endif