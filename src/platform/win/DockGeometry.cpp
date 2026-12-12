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

    QRect area = input.workArea.isEmpty()
        ? input.screen
        : input.workArea.intersected(input.screen);

    if (area.isEmpty()) {
        area = input.screen;
    }

    const bool vertical = isVerticalEdge(input.edge);

    const int cross = vertical
        ? area.width()
        : area.height();

    const int along = vertical
        ? area.height()
        : area.width();

    const int depth = std::min(383, cross);

    const int minLength = std::min(
        along,
        std::max(1, (along + 3) / 4)
    );

    const int length = std::clamp(
        static_cast<int>(std::lround(
            along * std::clamp(input.lengthRatio, 0.25, 1.0)
        )),
        minLength,
        along
    );

    const int freeAlong = along - length;

    const int offset = static_cast<int>(std::lround(
        freeAlong * std::clamp(input.positionRatio, 0.0, 1.0)
    ));

    DockLayout layout;

    layout.edge = input.edge;
    layout.workArea = area;

    layout.stripWidth = std::clamp(
        input.stripWidth,
        1,
        std::min(12, depth)
    );

    switch (input.edge) {
        case DockEdge::Left:
            layout.expanded = QRect(
                area.left(),
                area.top() + offset,
                depth,
                length
            );
            break;

        case DockEdge::Right:
            layout.expanded = QRect(
                area.right() + 1 - depth,
                area.top() + offset,
                depth,
                length
            );
            break;

        case DockEdge::Top:
            layout.expanded = QRect(
                area.left() + offset,
                area.top(),
                length,
                depth
            );
            break;

        case DockEdge::Bottom:
            layout.expanded = QRect(
                area.left() + offset,
                area.bottom() + 1 - depth,
                length,
                depth
            );
            break;
    }

    return layout;
}

QRect DockGeometry::rectAt(const DockLayout& layout, double progress) {
    const double p = std::clamp(progress, 0.0, 1.0);

    const bool vertical = isVerticalEdge(layout.edge);

    const int full = vertical
        ? layout.expanded.width()
        : layout.expanded.height();

    const int offset = static_cast<int>(
        std::lround((full - layout.stripWidth) * (1.0 - p))
    );

    QRect rect = layout.expanded;

    switch (layout.edge) {
        case DockEdge::Left:
            rect.translate(-offset, 0);
            break;

        case DockEdge::Right:
            rect.translate(offset, 0);
            break;

        case DockEdge::Top:
            rect.translate(0, -offset);
            break;

        case DockEdge::Bottom:
            rect.translate(0, offset);
            break;
    }

    return rect;
}

bool DockGeometry::isEdgeShared(const QRect& screen, DockEdge edge, const QList<QRect>& others) {
    for (const QRect& other : others) {
        const bool vertical = isVerticalEdge(edge);
        const bool overlaps = vertical
            ? other.top() <= screen.bottom() && other.bottom() >= screen.top()
            : other.left() <= screen.right() && other.right() >= screen.left();
        if (!overlaps) continue;
        int gap = 0;
        switch (edge) {
        case DockEdge::Right: gap = other.left() - screen.right() - 1; break;
        case DockEdge::Left: gap = screen.left() - other.right() - 1; break;
        case DockEdge::Bottom: gap = other.top() - screen.bottom() - 1; break;
        case DockEdge::Top: gap = screen.top() - other.bottom() - 1; break;
        }
        if (std::abs(gap) <= kSharedEdgeTolerancePx) return true;
    }
    return false;
}

DockEdge DockGeometry::chooseEdge(const QRect& screen, const QList<QRect>& others, DockEdge wanted) {
    if (!isEdgeShared(screen, wanted, others)) return wanted;
    const DockEdge alternative = opposite(wanted);
    return isEdgeShared(screen, alternative, others) ? wanted : alternative;
}

AutoHideEdges queryAutoHideEdges(const QPoint& monitorTopLeft) {
#ifdef _WIN32
    const POINT point{monitorTopLeft.x(), monitorTopLeft.y()};
    const HMONITOR monitor = MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (monitor == nullptr || GetMonitorInfoW(monitor, &info) == FALSE) return {};
    const auto hasAutoHideBar = [&info](UINT edge) {
        APPBARDATA data{};
        data.cbSize = sizeof(data);
        data.uEdge = edge;
        data.rc = info.rcMonitor;
        return SHAppBarMessage(ABM_GETAUTOHIDEBAREX, &data) != 0;
    };
    return {hasAutoHideBar(ABE_LEFT), hasAutoHideBar(ABE_TOP),
            hasAutoHideBar(ABE_RIGHT), hasAutoHideBar(ABE_BOTTOM)};
#else
    static_cast<void>(monitorTopLeft);
    return {};
#endif
}
} // namespace notebar
