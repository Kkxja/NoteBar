#pragma once

#include <QString>

#include <filesystem>

namespace notebar::test {

inline std::filesystem::path toPath(const QString& text) {
    return std::filesystem::path(text.toStdWString());
}

inline QString toQString(const std::filesystem::path& path) {
    return QString::fromStdWString(path.wstring());
}

} // namespace notebar::test