#include "controllers/DockController.h"

#include <QCursor>
#include <QEasingCurve>
#include <QGuiApplication>
#include <QScreen>

#include <algorithm>
#include <cmath>
#include <utility>

#include "platform/win/WindowStyle.h"

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <shellapi.h>

#endif

namespace notebar {

namespace {

constexpr int kRelayoutDebounceMs = 50;

QScreen* pickScreen(const QString& name) {
    if (!name.isEmpty()) {
        for (QScreen* screen : QGuiApplication::screens()) {
            if (screen->name() == name) {
                return screen;
            }
        }
    }
    return QGuiApplication::primaryScreen();
}

std::optional<DockEdge> taskbarEdge() {
#ifdef _WIN32
    APPBARDATA data{};
    data.cbSize = sizeof(data);

    if (SHAppBarMessage(ABM_GETTASKBARPOS, &data) == 0) {
        return std::nullopt;
    }

    switch (data.uEdge) {
        case ABE_LEFT:
            return DockEdge::Left;

        case ABE_RIGHT:
            return DockEdge::Right;

        case ABE_TOP:
            return DockEdge::Top;

        case ABE_BOTTOM:
            return DockEdge::Bottom;
    }
#endif

    return std::nullopt;
}

DockEdge nextEdge(DockEdge edge) {
    switch (edge) {
        case DockEdge::Right:
            return DockEdge::Bottom;

        case DockEdge::Bottom:
            return DockEdge::Left;

        case DockEdge::Left:
            return DockEdge::Top;

        case DockEdge::Top:
            return DockEdge::Right;
    }

    return DockEdge::Right;
}

std::optional<DockEdge> availableEdge(
    QScreen* screen,
    DockEdge wanted
) {
    if (!screen) {
        return std::nullopt;
    }

    const auto occupied = taskbarEdge();

    if (occupied && wanted == *occupied) {
        return nextEdge(wanted);
    }

    return wanted;
}

std::optional<DockLayout> systemLayout(
    const DockSettings& settings
) {
    QScreen* screen = pickScreen(settings.screenName);

    if (!screen) {
        return std::nullopt;
    }

    const auto allowed = availableEdge(
        screen,
        settings.edge
    );

    if (!allowed) {
        return std::nullopt;
    }

    DockInput input;

    input.screen = screen->geometry();
    input.workArea = screen->availableGeometry();

    input.edge = *allowed;

    input.depthRatio = settings.depthRatio;
    input.lengthRatio = settings.lengthRatio;
    input.stripWidth = settings.stripWidth;
    input.positionRatio = settings.positionRatio;

    return DockGeometry::compute(input);
}
} // namespace

DockController::DockController(DockSettings settings, QObject* parent)
    : QObject(parent), settings_(std::move(settings)), layoutSource_(&systemLayout) {
    settings_.depthRatio = std::clamp(settings_.depthRatio, 0.25, 0.75);
    settings_.lengthRatio = std::clamp(settings_.lengthRatio, 0.25, 1.0);
    settings_.positionRatio = std::clamp(settings_.positionRatio, 0.0, 1.0);
    expandTimer_.setSingleShot(true);
    expandTimer_.setInterval(settings_.hoverDelayMs);
    collapseTimer_.setSingleShot(true);
    collapseTimer_.setInterval(settings_.hideDelayMs);
    relayoutTimer_.setSingleShot(true);
    relayoutTimer_.setInterval(kRelayoutDebounceMs);

    resizeTimer_.setInterval(16);
    resizeTimer_.setTimerType(Qt::PreciseTimer);

    connect(&resizeTimer_, &QTimer::timeout,
        this, &DockController::updateResize);

    
    moveTimer_.setInterval(16);
    moveTimer_.setTimerType(Qt::PreciseTimer);

    connect(
        &moveTimer_,
        &QTimer::timeout,
        this,
        &DockController::updateMove
    );

    connect(&expandTimer_, &QTimer::timeout, this, &DockController::onExpandTimer);
    connect(&collapseTimer_, &QTimer::timeout, this, &DockController::onCollapseTimer);
    connect(&relayoutTimer_, &QTimer::timeout, this, &DockController::refreshLayout);
    connect(&animation_, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        if (state_ == State::SlidingOut || state_ == State::SlidingIn) {
            setProgress(value.toReal());
        }
    });
    connect(&animation_, &QVariantAnimation::finished, this, &DockController::onSlideFinished);
}

int DockController::panelWidth() const {
    return layout_.has_value() ? layout_->expanded.width() : 0;
}

int DockController::panelHeight() const {
    return layout_.has_value() ? layout_->expanded.height() : 0;
}

bool DockController::edgeIsRight() const {
    return (layout_.has_value() ? layout_->edge : settings_.edge) == DockEdge::Right;
}

bool DockController::edgeIsBottom() const {
    return (layout_.has_value() ? layout_->edge : settings_.edge) == DockEdge::Bottom;
}

QString DockController::dockEdge() const {
    const DockEdge edge = layout_
        ? layout_->edge
        : settings_.edge;

    switch (edge) {
        case DockEdge::Left:
            return QStringLiteral("left");

        case DockEdge::Right:
            return QStringLiteral("right");

        case DockEdge::Top:
            return QStringLiteral("top");

        case DockEdge::Bottom:
            return QStringLiteral("bottom");
    }

    return QStringLiteral("right");
}

void DockController::attachWindow(QWindow* window) {
    window_ = window;
    if (window == nullptr) {
        return;
    }

    WindowStyle::applyDockStyle(window);
    rectSink_ = [guard = QPointer<QWindow>(window)](const QRect& rect) {
    if (!guard) {
        return;
    }

    if (guard->size() == rect.size()) {
        guard->setPosition(rect.topLeft());
    } else {
        guard->setGeometry(rect);
    }
    };

    watchScreens();
    refreshLayout();

    window->show();
    WindowStyle::keepOnTop(window);
}

void DockController::refreshLayout() {
    if (!layoutSource_) {
        return;
    }

    std::optional<DockLayout> fresh =
        layoutSource_(settings_);

    if (!fresh.has_value()) {
        return;
    }

    layout_ = fresh;
    settings_.edge = layout_->edge;

    applyGeometry();

    emit layoutChanged();
}

void DockController::moveBy(qreal delta) {
    if (!layout_ || qFuzzyIsNull(delta)) {
        return;
    }

    const QRect area = layout_->workArea;

    const bool vertical =
        isVerticalEdge(layout_->edge);

    const int start = vertical
        ? area.top()
        : area.left();

    const int length = vertical
        ? layout_->expanded.height()
        : layout_->expanded.width();

    const int extent = vertical
        ? area.height()
        : area.width();

    const int free = std::max(0, extent - length);

    const int origin = vertical
        ? layout_->expanded.top()
        : layout_->expanded.left();

    const qreal accumulated =
        moveRemainder_ + delta;

    const int pixelDelta =
        static_cast<int>(std::lround(accumulated));

    moveRemainder_ = accumulated - pixelDelta;

    if (pixelDelta == 0) {
        return;
    }

    const int offset = std::clamp(
        origin + pixelDelta - start,
        0,
        free
    );

    const int newOrigin = start + offset;
    const int movement = newOrigin - origin;

    if (offset == 0 || offset == free) {
        moveRemainder_ = 0.0;
    }

    if (movement == 0) {
        return;
    }

    settings_.positionRatio = free == 0
        ? 0.0
        : static_cast<double>(offset) / free;

    if (vertical) {
        layout_->expanded.translate(0, movement);
    } else {
        layout_->expanded.translate(movement, 0);
    }

    applyGeometry();

    emit positionChanged();

    if (!moving_) {
        emit settingsChanged();
    }
}

void DockController::resetMoveRemainder() {
    moveRemainder_ = 0.0;
}

void DockController::beginMove() {
    if (!layout_ || moving_ || resizing_) {
        return;
    }

    moving_ = true;

    moveRemainder_ = 0.0;

    lastMoveCursorPosition_ = QCursor::pos();

    expandTimer_.stop();
    collapseTimer_.stop();

    moveTimer_.start();
}

void DockController::updateMove() {
    if (!moving_ || !layout_) {
        return;
    }

    const QPoint currentPosition = QCursor::pos();

    const QPoint delta =
        currentPosition - lastMoveCursorPosition_;

    lastMoveCursorPosition_ = currentPosition;

    const bool vertical =
        isVerticalEdge(layout_->edge);

    const int offset = vertical
        ? delta.y()
        : delta.x();

    moveBy(offset);
}

void DockController::endMove() {
    if (!moving_) {
        return;
    }

    updateMove();

    moveTimer_.stop();

    moving_ = false;
    moveRemainder_ = 0.0;

    emit settingsChanged();

    updateTimers();
}

void DockController::resizeDepthBy(int delta) {
    static_cast<void>(delta);
}

void DockController::beginResize(bool depth) {
    if (!layout_ || resizing_) {
        return;
    }

    resizing_ = true;
    resizingDepth_ = depth;

    lastCursorPosition_ = QCursor::pos();

    collapseTimer_.stop();
    resizeTimer_.start();
}

void DockController::updateResize() {
    if (!resizing_ || !layout_) {
        return;
    }

    const QPoint currentPosition = QCursor::pos();
    const QPoint delta = currentPosition - lastCursorPosition_;

    lastCursorPosition_ = currentPosition;

    const bool vertical = isVerticalEdge(layout_->edge);

    if (resizingDepth_) {
        const int offset = vertical ? delta.x() : delta.y();
        const int direction =
            (edgeIsRight() || edgeIsBottom()) ? -1 : 1;

        resizeDepthBy(offset * direction);
    } else {
        const int offset = vertical ? delta.y() : delta.x();

        resizeLengthBy(offset);
    }
}

void DockController::endResize() {
    if (!resizing_) {
        return;
    }

    updateResize();

    resizeTimer_.stop();
    resizing_ = false;

    emit settingsChanged();
    updateTimers();
}

void DockController::resizeLengthBy(int delta) {
    if (!layout_ || delta == 0) return;
    const QRect area = layout_->workArea;
    const bool vertical = isVerticalEdge(layout_->edge);
    const int extent = vertical ? area.height() : area.width();
    const int current = vertical ? layout_->expanded.height() : layout_->expanded.width();
    const int minimum = std::max(1, (extent + 3) / 4);
    const int size = static_cast<int>(std::clamp<long long>(static_cast<long long>(current) + delta, minimum, extent));
    if (size == current) return;
    const int origin = vertical ? layout_->expanded.top() : layout_->expanded.left();
    const int areaOrigin = vertical ? area.top() : area.left();
    const int freeLength = extent - size;
    const int offset = std::clamp(origin - areaOrigin, 0, freeLength);
    settings_.lengthRatio = static_cast<double>(size) / extent;
    settings_.positionRatio = freeLength == 0 ? 0.0 : static_cast<double>(offset) / freeLength;
    refreshLayout();
    emit positionChanged();

    if (!resizing_) {
    emit settingsChanged();
    }
}

void DockController::setDockEdge(const QString& edge) {
    DockEdge value;

    if (edge == QStringLiteral("left")) {
        value = DockEdge::Left;
    } else if (edge == QStringLiteral("right")) {
        value = DockEdge::Right;
    } else if (edge == QStringLiteral("top")) {
        value = DockEdge::Top;
    } else if (edge == QStringLiteral("bottom")) {
        value = DockEdge::Bottom;
    } else {
        return;
    }

    QScreen* screen = pickScreen(settings_.screenName);

    const auto allowed = availableEdge(screen, value);

    if (!allowed) {
        return;
    }

    value = *allowed;

    if (settings_.edge == value) {
        return;
    }

    if (resizing_) {
        endResize();
    }

    settings_.edge = value;

    if (!isVerticalEdge(value) && screen) {
        const int screenWidth = screen->geometry().width();

        const int availableWidth =
            screen->availableGeometry().width();

        if (availableWidth > 0) {
            settings_.lengthRatio = std::clamp(
                (screenWidth * 5.0 / 11.0) / availableWidth,
                0.25,
                1.0
            );
        }
    }

    lastRect_ = QRect();

    refreshLayout();

    emit settingsChanged();
}

void DockController::setHovered(bool hovered) {
    if (hovered_ == hovered) {
        return;
    }
    hovered_ = hovered;
    if (!hovered_) {
        suppressExpand_ = false;
    }
    updateTimers();
}

void DockController::setActive(bool active) {
    if (active_ == active) {
        return;
    }
    active_ = active;
    updateTimers();
}

void DockController::setLocked(bool locked) {
    if (locked_ == locked) {
        return;
    }
    locked_ = locked;
    emit lockedChanged();
    updateTimers();
}

void DockController::expand() {
    expandTimer_.stop();
    collapseTimer_.stop();
    if (isOpen()) {
        return;
    }
    startSlide(1.0, State::SlidingOut);
}

void DockController::collapse() {
    suppressExpand_ = hovered_;
    setLocked(false);
    expandTimer_.stop();
    collapseTimer_.stop();
    if (state_ == State::Collapsed || state_ == State::SlidingIn) {
        return;
    }
    startSlide(0.0, State::SlidingIn);
}

void DockController::updateTimers() {
    if (resizing_ || moving_) {
    expandTimer_.stop();
    collapseTimer_.stop();
    return;
    }

    if (hovered_) {
        collapseTimer_.stop();
        if (!isOpen() && !suppressExpand_ && !expandTimer_.isActive()) {
            expandTimer_.start();
        }
        return;
    }

    expandTimer_.stop();
    if (isOpen() && !locked_) {
        if (!collapseTimer_.isActive()) {
            collapseTimer_.start();
        }
    } else {
        collapseTimer_.stop();
    }
}

void DockController::onExpandTimer() {
    if (hovered_ && !suppressExpand_ && !isOpen()) {
        expand();
    }
}

void DockController::onCollapseTimer() {
    if (!hovered_ && !locked_ && !moving_ && !resizing_ && isOpen()) {
        startSlide(0.0, State::SlidingIn);
    }
}

void DockController::startSlide(qreal target, State during) {
    animation_.stop();
    target_ = target;

    const qreal start = progress_;
    const qreal distance = std::abs(target - start);
    if (distance < 1e-9 || settings_.slideDurationMs <= 0) {
        setProgress(target);
        setState(target >= 1.0 ? State::Expanded : State::Collapsed);
        return;
    }

    animation_.setDuration(std::max(1, static_cast<int>(settings_.slideDurationMs * distance)));
    animation_.setEasingCurve(target > start ? QEasingCurve::OutQuart : QEasingCurve::InQuart);
    animation_.setStartValue(start);
    animation_.setEndValue(target);

    setState(during);
    if (target > start) {
        WindowStyle::keepOnTop(window_.data());
    }
    animation_.start();
}

void DockController::onSlideFinished() {
    if (state_ != State::SlidingOut && state_ != State::SlidingIn) {
        return;
    }
    setProgress(target_);
    setState(target_ >= 1.0 ? State::Expanded : State::Collapsed);
}

void DockController::setState(State state) {
    if (state_ == state) {
        return;
    }
    state_ = state;
    emit stateChanged();
    updateTimers();
}

void DockController::setProgress(qreal progress) {
    const qreal clamped = std::clamp<qreal>(progress, 0.0, 1.0);
    if (clamped == progress_) {
        return;
    }
    progress_ = clamped;
    applyGeometry();
    emit progressChanged();
}

void DockController::applyGeometry() {
    if (!layout_.has_value() || !rectSink_) {
        return;
    }
    const QRect rect = DockGeometry::rectAt(*layout_, progress_);
    if (rect == lastRect_) {
        return;
    }
    lastRect_ = rect;
    rectSink_(rect);
}

void DockController::watchScreens() {
    if (screensWatched_ || qGuiApp == nullptr) {
        return;
    }
    screensWatched_ = true;

    for (QScreen* screen : QGuiApplication::screens()) {
        connectScreen(screen);
    }
    connect(qGuiApp, &QGuiApplication::screenAdded, this, [this](QScreen* screen) {
        connectScreen(screen);
        relayoutTimer_.start();
    });
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, [this] { relayoutTimer_.start(); });
    connect(qGuiApp, &QGuiApplication::primaryScreenChanged, this, [this] { relayoutTimer_.start(); });
}

void DockController::connectScreen(QScreen* screen) {
    connect(screen, &QScreen::geometryChanged, this, [this] { relayoutTimer_.start(); });
    connect(screen, &QScreen::availableGeometryChanged, this, [this] { relayoutTimer_.start(); });
}

} // namespace notebar
