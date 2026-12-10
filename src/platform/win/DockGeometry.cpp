#include "platform/win/DockGeometry.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <shellapi.h>

#ifndef ABM_GETAUTOHIDEBAREX
#define ABM_GETAUTOHIDEBAREX 0x0000000b
#endif
#endif

namespace notebar {

std::optional<DockLayout> DockGeometry::compute(const DockInput& input) {
    if (input.screen.isEmpty()) {
        return std::nullopt;
    }

    QRect area = input.workArea.isEmpty() ? input.screen : input.workArea.intersected(input.screen);
    if (area.isEmpty()) {
        area = input.screen;
    }

    // Автоприхована панель завдань: не закриваємо крайню смужку її зони виклику.
    // Видима панель завдань уже виключена з робочої області, відступ їй не потрібен.
    if (input.autoHide.top) {
        area.setTop(area.top() + kAutoHideGapPx);
    }
    if (input.autoHide.bottom) {
        area.setBottom(area.bottom() - kAutoHideGapPx);
    }
    if (input.edge == DockEdge::Right && input.autoHide.right) {
        area.setRight(area.right() - kAutoHideGapPx);
    }
    if (input.edge == DockEdge::Left && input.autoHide.left) {
        area.setLeft(area.left() + kAutoHideGapPx);
    }
    if (area.isEmpty()) {
        return std::nullopt;
    }

    // Панель не ширша за половину робочої області.
    const int width = std::clamp(input.panelWidth, 1, std::max(1, area.width() / 2));

    DockLayout layout;
    layout.edge = input.edge;
    layout.stripWidth = std::clamp(input.stripWidth, 1, width);
    layout.workArea = area;
    const double heightRatio = std::clamp(input.panelHeightRatio, 0.25, 0.75);
    const int minHeight = std::max(1, (area.height() + 3) / 4);
    const int maxHeight = std::max(minHeight, area.height() * 3 / 4);
    const int height = std::clamp(static_cast<int>(std::lround(area.height() * heightRatio)),
                                  minHeight, maxHeight);
    const int freeHeight = area.height() - height;
    const double positionRatio = std::clamp(input.positionRatio, 0.0, 1.0);
    const int top = area.top() + static_cast<int>(std::lround(freeHeight * positionRatio));
    layout.expanded = (input.edge == DockEdge::Right)
                          ? QRect(area.right() + 1 - width, top, width, height)
                          : QRect(area.left(), top, width, height);
    return layout;
}

QRect DockGeometry::rectAt(const DockLayout& layout, double progress) {
    const double clamped = std::clamp(progress, 0.0, 1.0);
    const int full = layout.expanded.width();
    const int width =
        layout.stripWidth + static_cast<int>(std::lround((full - layout.stripWidth) * clamped));

    QRect rect = layout.expanded;
    rect.setWidth(width);
    if (layout.edge == DockEdge::Right) {
        rect.moveRight(layout.expanded.right()); // правий край нерухомий
    }
    return rect;
}

bool DockGeometry::isEdgeShared(const QRect& screen, DockEdge edge, const QList<QRect>& others) {
    for (const QRect& other : others) {
        const bool overlapsVertically = other.top() <= screen.bottom() && other.bottom() >= screen.top();
        if (!overlapsVertically) {
            continue;
        }
        const int gap = (edge == DockEdge::Right) ? other.left() - (screen.right() + 1)
                                                  : screen.left() - (other.right() + 1);
        if (std::abs(gap) <= kSharedEdgeTolerancePx) {
            return true;
        }
    }
    return false;
}

DockEdge DockGeometry::chooseEdge(const QRect& screen, const QList<QRect>& others, DockEdge wanted) {
    if (!isEdgeShared(screen, wanted, others)) {
        return wanted;
    }
    const DockEdge alternative = opposite(wanted);
    return isEdgeShared(screen, alternative, others) ? wanted : alternative;
}

AutoHideEdges queryAutoHideEdges(const QPoint& monitorTopLeft) {
#ifdef _WIN32
    const POINT point{monitorTopLeft.x(), monitorTopLeft.y()};
    const HMONITOR monitor = MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (monitor == nullptr || GetMonitorInfoW(monitor, &info) == FALSE) {
        return {};
    }

    const auto hasAutoHideBar = [&info](UINT edge) {
        APPBARDATA data{};
        data.cbSize = sizeof(data);
        data.uEdge = edge;
        data.rc = info.rcMonitor;
        // Повертає HWND автоприхованої панелі на цьому краї цього монітора або 0.
        return SHAppBarMessage(ABM_GETAUTOHIDEBAREX, &data) != 0;
    };

    AutoHideEdges edges;
    edges.left = hasAutoHideBar(ABE_LEFT);
    edges.top = hasAutoHideBar(ABE_TOP);
    edges.right = hasAutoHideBar(ABE_RIGHT);
    edges.bottom = hasAutoHideBar(ABE_BOTTOM);
    return edges;
#else
    static_cast<void>(monitorTopLeft);
    return {};
#endif
}

} // namespace notebar
