#include "app/AppPaths.h"

#include <QStandardPaths>
#include <QString>
#include <QtGlobal>

#include <utility>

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

AppPaths::AppPaths(std::filesystem::path root) : root_(std::move(root)) {}

AppPaths AppPaths::forCurrentUser() {
    QString base = qEnvironmentVariable("APPDATA");
    if (base.isEmpty()) {
        base = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    }
    return AppPaths(std::filesystem::path(base.toStdWString()) / "NoteBar");
}

void AppPaths::ensureDirectories() const {
    std::filesystem::create_directories(root_);
    std::filesystem::create_directories(imagesDir());
    hide(root_);
}

void AppPaths::hide(const std::filesystem::path& path) {
#ifdef _WIN32
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        return;
    }
    SetFileAttributesW(path.c_str(), attributes | FILE_ATTRIBUTE_HIDDEN);
#else
    static_cast<void>(path);
#endif
}

} // namespace notebar