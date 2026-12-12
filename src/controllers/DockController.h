#pragma once

#include <QPoint>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QTimer>
#include <QVariantAnimation>
#include <QWindow>

#include <functional>
#include <optional>

#include "platform/win/DockGeometry.h"

namespace notebar {

struct DockSettings {
    DockEdge edge = DockEdge::Right;  // бажана сторона
    bool avoidSharedEdge = true;      // не обирати край, що межує з іншим монітором
    double depthRatio = 0.30;
    double lengthRatio = 0.50;
    int stripWidth = 10;
    double positionRatio = 0.5;
    int hoverDelayMs = 150;           // скільки курсор має бути на смужці, щоб панель відкрилась
    int hideDelayMs = 450;            // скільки панель чекає після відходу курсора
    int slideDurationMs = 280;        // повне висування від смужки до панелі
    QString screenName;               // порожній означає основний екран
};

// Стан і геометрія панелі біля краю екрана.
//
//   Collapsed ──hover/клік──► SlidingOut ──► Expanded ──курсор пішов──► SlidingIn ──► Collapsed
//
// Панель не ховається, поки вікно активне (у ньому клікали чи друкують) або утримується
// кнопкою. Висування й ховання можна розвернути посеред шляху. Керує вікном через
// RectSink (за замовчуванням QWindow::setGeometry), а розкладку бере з LayoutSource
// (за замовчуванням QScreen); обидва замінні, тож логіка тестується без екранів.
class DockController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool collapsed READ isCollapsed NOTIFY stateChanged)
    Q_PROPERTY(bool expanded READ isExpanded NOTIFY stateChanged)
    Q_PROPERTY(qreal progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(int panelWidth READ panelWidth NOTIFY layoutChanged)
    Q_PROPERTY(int panelHeight READ panelHeight NOTIFY layoutChanged)
    Q_PROPERTY(bool edgeIsRight READ edgeIsRight NOTIFY layoutChanged)
    Q_PROPERTY(bool edgeIsBottom READ edgeIsBottom NOTIFY layoutChanged)
    Q_PROPERTY(bool verticalEdge READ verticalEdge NOTIFY layoutChanged)
    Q_PROPERTY(QString dockEdge READ dockEdge WRITE setDockEdge NOTIFY layoutChanged)
    Q_PROPERTY(bool locked READ locked WRITE setLocked NOTIFY lockedChanged)

public:
    enum class State {
        Collapsed,
        SlidingOut,
        Expanded,
        SlidingIn,
    };
    Q_ENUM(State)

    using LayoutSource = std::function<std::optional<DockLayout>(const DockSettings&)>;
    using RectSink = std::function<void(const QRect&)>;

    explicit DockController(DockSettings settings = DockSettings{}, QObject* parent = nullptr);

    State state() const noexcept { return state_; }
    bool isCollapsed() const noexcept { return state_ == State::Collapsed; }
    bool isExpanded() const noexcept { return state_ == State::Expanded; }
    qreal progress() const noexcept { return progress_; }
    int panelWidth() const;
    int panelHeight() const;
    double depthRatio() const noexcept { return settings_.depthRatio; }
    double lengthRatio() const noexcept { return settings_.lengthRatio; }
    double positionRatio() const noexcept { return settings_.positionRatio; }
    bool edgeIsRight() const;
    bool edgeIsBottom() const;
    bool verticalEdge() const noexcept { return isVerticalEdge(settings_.edge); }
    QString dockEdge() const;
    bool locked() const noexcept { return locked_; }

    // Підключає вікно: стиль, розкладка, спостереження за екранами, show().
    void attachWindow(QWindow* window);

    // Шви для тестів (attachWindow ставить свої значення за замовчуванням).
    void setLayoutSource(LayoutSource source) { layoutSource_ = std::move(source); }
    void setRectSink(RectSink sink) { rectSink_ = std::move(sink); }

    // Перераховує розкладку й одразу застосовує її. Без розкладки нічого не змінює.
    void refreshLayout();
    Q_INVOKABLE void moveBy(qreal delta);
    Q_INVOKABLE void resetMoveRemainder();
    Q_INVOKABLE void beginMove();
    Q_INVOKABLE void endMove();
    Q_INVOKABLE void resizeDepthBy(int delta);
    Q_INVOKABLE void resizeLengthBy(int delta);
    Q_INVOKABLE void beginResize(bool depth);
    Q_INVOKABLE void endResize();
    Q_INVOKABLE void setDockEdge(const QString& edge);

public slots:
    void setHovered(bool hovered);
    void setActive(bool active);
    void setLocked(bool locked);
    void expand();
    // Явне згортання (Esc): знімає утримання й не дає панелі вискочити знову,
    // поки курсор лишається над нею.
    void collapse();

signals:
    void stateChanged();
    void progressChanged();
    void layoutChanged();
    void lockedChanged();
    void panelHeightChanged();
    void positionChanged();
    void settingsChanged();

private:
    void onExpandTimer();
    void onCollapseTimer();
    void onSlideFinished();

    bool isOpen() const noexcept { return state_ == State::SlidingOut || state_ == State::Expanded; }
    void setState(State state);
    void setProgress(qreal progress);
    void startSlide(qreal target, State during);
    void updateTimers();
    void applyGeometry();
    void watchScreens();
    void connectScreen(QScreen* screen);
    void updateResize();
    void updateMove();

    DockSettings settings_;
    LayoutSource layoutSource_;
    RectSink rectSink_;
    std::optional<DockLayout> layout_;
    QRect lastRect_;
    QPointer<QWindow> window_;

    State state_ = State::Collapsed;
    qreal progress_ = 0.0;
    qreal target_ = 0.0;
    bool hovered_ = false;
    bool active_ = false;
    bool locked_ = false;
    bool suppressExpand_ = false;
    bool screensWatched_ = false;
    qreal moveRemainder_ = 0.0;

    QTimer expandTimer_;
    QTimer collapseTimer_;
    QTimer relayoutTimer_;
    QVariantAnimation animation_;

    QTimer resizeTimer_;
    QPoint lastCursorPosition_;

    bool resizing_ = false;
    bool resizingDepth_ = false;

    QTimer moveTimer_;
    QPoint lastMoveCursorPosition_;
    bool moving_ = false;
};

} // namespace notebar
