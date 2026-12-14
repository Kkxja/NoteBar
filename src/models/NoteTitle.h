#pragma once

#include <QString>
#include <QStringList>

namespace notebar {

constexpr int kMaxTitleLength = 80;
constexpr int kMaxTitleWords = 10;

inline QString normalizeTitle(const QString& title) {
    return title.simplified();
}

inline bool isValidTitle(const QString& title) {
    const QString normalized = normalizeTitle(title);

    if (normalized.size() > kMaxTitleLength) {
        return false;
    }

    if (normalized.isEmpty()) {
        return true;
    }

    return normalized.split(
        QChar(' '),
        Qt::SkipEmptyParts
    ).size() <= kMaxTitleWords;
}

}