#pragma once

#include <QList>
#include <QPoint>
#include <QRect>

#include <optional>

namespace notebar {

// Сторона, до якої прикріплена панель.
enum class DockEdge {
    Left,
    Right,
};

constexpr DockEdge opposite(DockEdge edge) noexcept {
    return edge == DockEdge::Right ? DockEdge::Left : DockEdge::Right;
}

// З яких боків монітора є панель завдань, що автоматично ховається.
struct AutoHideEdges {
    bool left = false;
    bool top = false;
    bool right = false;
    bool bottom = false;
};

struct DockInput {
    double panelHeightRatio = 1.0;
    double positionRatio = 0.5;
    QRect screen;   // повна геометрія монітора
    QRect workArea; // робоча область (без панелі завдань); порожня означає весь монітор
    DockEdge edge = DockEdge::Right;
    int panelWidth = 380; // ширина розгорнутої панелі
    int stripWidth = 4;   // ширина згорнутої смужки
    AutoHideEdges autoHide;
};

struct DockLayout {
    QRect workArea;
    QRect expanded;        // розгорнута панель, притиснута до краю
    int stripWidth = 4;    // ширина смужки, до якої панель згортається
    DockEdge edge = DockEdge::Right;
};

// Чисті обчислення розкладки панелі: без QScreen і Win32, тож тестуються без екранів.
class DockGeometry {
public:
    // Відступ від краю монітора, де є автоприхована панель завдань, щоб не
    // перекривати її зону виклику.
    static constexpr int kAutoHideGapPx = 2;
    // Допуск, з яким краї сусідніх моніторів вважаються спільними.
    static constexpr int kSharedEdgeTolerancePx = 2;

    // nullopt, якщо монітор порожній або робочої області не лишилося.
    static std::optional<DockLayout> compute(const DockInput& input);

    // Прямокутник вікна для progress від 0 (смужка) до 1 (повна панель). Край, до якого
    // прикріплена панель, лишається на місці, змінюється лише ширина.
    static QRect rectAt(const DockLayout& layout, double progress);

    // Чи межує цей край монітора з іншим монітором (за вертикальним перекриттям).
    static bool isEdgeShared(const QRect& screen, DockEdge edge, const QList<QRect>& others);

    // Бажана сторона, якщо вона не межує з іншим монітором, інакше протилежна
    // (якщо вона вільна), інакше бажана.
    static DockEdge chooseEdge(const QRect& screen, const QList<QRect>& others, DockEdge wanted);
};

// Windows 8.1+: чи є автоприхована панель завдань на кожному боці монітора, у лівому
// верхньому куті якого лежить точка (у власних координатах пікселів). Інші системи: ніде.
AutoHideEdges queryAutoHideEdges(const QPoint& monitorTopLeft);

} // namespace notebar
