#include "controllers/DockController.h"

#include <QEasingCurve>
#include <QGuiApplication>
#include <QScreen>

#include <algorithm>
#include <cmath>
#include <utility>

#include "platform/win/WindowStyle.h"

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

std::optional<DockLayout> systemLayout(const DockSettings& settings) {
    QScreen* screen = pickScreen(settings.screenName);
    if (screen == nullptr) {
        return std::nullopt;
    }

    QList<QRect> others;
    for (QScreen* other : QGuiApplication::screens()) {
        if (other != screen) {
            others.append(other->geometry());
        }
    }

    DockInput input;
    input.screen = screen->geometry();
    input.workArea = screen->availableGeometry();
    input.edge = settings.avoidSharedEdge
                     ? DockGeometry::chooseEdge(input.screen, others, settings.edge)
                     : settings.edge;
    input.panelWidth = settings.panelWidth;
    input.stripWidth = settings.stripWidth;
    input.panelHeightRatio = settings.panelHeightRatio;
    input.positionRatio = settings.positionRatio;
    input.autoHide = queryAutoHideEdges(input.screen.topLeft());
    return DockGeometry::compute(input);
}

} // namespace

DockController::DockController(DockSettings settings, QObject* parent)
    : QObject(parent), settings_(std::move(settings)), layoutSource_(&systemLayout) {
    settings_.panelWidth = std::clamp(settings_.panelWidth, 1, 2000);
    settings_.panelHeightRatio = std::clamp(settings_.panelHeightRatio, 0.25, 0.75);
    settings_.positionRatio = std::clamp(settings_.positionRatio, 0.0, 1.0);
    expandTimer_.setSingleShot(true);
    expandTimer_.setInterval(settings_.hoverDelayMs);
    collapseTimer_.setSingleShot(true);
    collapseTimer_.setInterval(settings_.hideDelayMs);
    relayoutTimer_.setSingleShot(true);
    relayoutTimer_.setInterval(kRelayoutDebounceMs);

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
    return layout_.has_value() ? layout_->expanded.width() : settings_.panelWidth;
}

int DockController::panelHeight() const {
    return layout_.has_value() ? layout_->expanded.height() : 0;
}

bool DockController::edgeIsRight() const {
    return (layout_.has_value() ? layout_->edge : settings_.edge) == DockEdge::Right;
}

void DockController::attachWindow(QWindow* window) {
    window_ = window;
    if (window == nullptr) {
        return;
    }

    WindowStyle::applyDockStyle(window);
    rectSink_ = [guard = QPointer<QWindow>(window)](const QRect& rect) {
        if (guard) {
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
    std::optional<DockLayout> fresh = layoutSource_(settings_);
    if (!fresh.has_value()) {
        return;
    }
    layout_ = fresh;
    lastRect_ = QRect();
    applyGeometry();
    emit layoutChanged();
}

void DockController::moveBy(int deltaY) {
    if (!layout_ || deltaY == 0) return;
    const QRect area = layout_->workArea;
    const int freeHeight = std::max(0, area.height() - layout_->expanded.height());
    const int top = std::clamp(layout_->expanded.top() + deltaY, area.top(), area.top() + freeHeight);
    const double ratio = freeHeight == 0 ? 0.0 : static_cast<double>(top - area.top()) / freeHeight;
    if (std::abs(settings_.positionRatio - ratio) < 1e-9) return;
    settings_.positionRatio = ratio;
    refreshLayout();
    emit positionChanged();
}

void DockController::resizeBy(int deltaY) {
    if (!layout_ || deltaY == 0) return;
    const QRect area = layout_->workArea;
    const int minHeight = std::max(1, (area.height() + 3) / 4);
    const int maxHeight = std::max(minHeight, area.height() * 3 / 4);
    const auto requested = static_cast<long long>(layout_->expanded.height()) + deltaY;
    const int height = static_cast<int>(std::clamp<long long>(requested, minHeight, maxHeight));
    if (height == layout_->expanded.height()) return;
    const int freeHeight = std::max(0, area.height() - height);
    const int top = std::clamp(layout_->expanded.top(), area.top(), area.top() + freeHeight);
    settings_.panelHeightRatio = static_cast<double>(height) / area.height();
    settings_.positionRatio = freeHeight == 0 ? 0.0 : static_cast<double>(top - area.top()) / freeHeight;
    refreshLayout();
    emit panelHeightChanged();
    emit positionChanged();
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
    if (hovered_) {
        collapseTimer_.stop();
        if (!isOpen() && !suppressExpand_ && !expandTimer_.isActive()) {
            expandTimer_.start();
        }
        return;
    }

    expandTimer_.stop();
    if (isOpen() && !active_ && !locked_) {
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
    if (!hovered_ && !active_ && !locked_ && isOpen()) {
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
    animation_.setEasingCurve(target > start ? QEasingCurve::OutCubic : QEasingCurve::InCubic);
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
