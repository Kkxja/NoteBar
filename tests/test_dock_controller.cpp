#include <QSignalSpy>
#include <QtTest>

#include <algorithm>
#include <optional>
#include <vector>

#include "controllers/DockController.h"

using namespace notebar;
using State = DockController::State;
using StateList = std::vector<State>;

namespace {

DockSettings fastSettings() {
    DockSettings settings;
    settings.hoverDelayMs = 15;
    settings.hideDelayMs = 25;
    settings.slideDurationMs = 120;
    return settings;
}

DockLayout rightLayout(int height = 540, int top = 270, int width = 380, int stripWidth = 10) {
    DockLayout layout;
    layout.expanded = QRect(1920 - width, top, width, height);
    layout.workArea = QRect(0, 0, 1920, 1080);
    layout.stripWidth = stripWidth;
    layout.edge = DockEdge::Right;
    return layout;
}

struct Env {
    DockController dock;
    std::vector<QRect> rects;
    StateList states;

    explicit Env(const DockSettings& settings = fastSettings()) : dock(settings) {
        dock.setLayoutSource([](const DockSettings& settings) {
            DockInput input;
            input.screen = QRect(0, 0, 1920, 1080);
            input.workArea = input.screen;
            input.edge = settings.edge;
            input.depthRatio = settings.depthRatio;
            input.lengthRatio = settings.lengthRatio;
            input.positionRatio = settings.positionRatio;
            input.stripWidth = settings.stripWidth;
            return DockGeometry::compute(input);
        });
        dock.setRectSink([this](const QRect& rect) { rects.push_back(rect); });
        QObject::connect(&dock, &DockController::stateChanged, &dock,
                         [this] { states.push_back(dock.state()); });
        dock.refreshLayout();
    }

    std::vector<int> positions() const {
    std::vector<int> result;
    for (const QRect& rect : rects) { result.push_back(rect.left()); }
    return result;
}

    void openByHover() {
        dock.setHovered(true);
        QTRY_VERIFY_WITH_TIMEOUT(dock.isExpanded(), 2000);
    }
};

} // namespace

class TestDockController : public QObject {
    Q_OBJECT

private slots:
    void startsCollapsedAsAThinStrip();
    void hoverExpandsAfterTheDelay();
    void shortHoverDoesNotExpand();
    void leavingCollapsesTheOpenPanel();
    void anActiveWindowStillCollapses();
    void lockingKeepsThePanelOpenUntilCollapse();
    void explicitCollapseDoesNotBounceBackWhileHovered();
    void hoveringDuringSlideInReversesIt();
    void collapseDuringSlideOutReverses();
    void layoutChangeRepositionsTheWindow();
    void canMoveAndResizeWithinBounds();
    void accumulatesSubpixelDragMovement();
    void supportsHorizontalEdgesAndFixedDepth();
    void worksWithoutAnyLayout();
};

void TestDockController::startsCollapsedAsAThinStrip() {
    Env env;

    QVERIFY(env.dock.isCollapsed());
    QCOMPARE(env.dock.progress(), 0.0);
    QVERIFY(!env.rects.empty());

    QCOMPARE(
        env.rects.back(),
        QRect(1910, 270, 383, 540)
    );

    QCOMPARE(
        env.rects.back()
            .intersected(QRect(0, 0, 1920, 1080))
            .width(),
        10
    );

    QCOMPARE(env.dock.panelWidth(), 383);

    QVERIFY(env.dock.edgeIsRight());
    QVERIFY(!env.dock.locked());
}

void TestDockController::hoverExpandsAfterTheDelay() {
    Env env;

    env.dock.setHovered(true);
    QVERIFY(env.dock.isCollapsed());

    QTRY_VERIFY_WITH_TIMEOUT(
        env.dock.isExpanded(), 2000
    );

    QCOMPARE(env.dock.progress(), 1.0);

    QCOMPARE(
        env.rects.back(),
        QRect(1537, 270, 383, 540)
    );

    const StateList expected{
        State::SlidingOut,
        State::Expanded
    };

    QVERIFY(env.states == expected);

    const auto positions = env.positions();

    QVERIFY(
        std::is_sorted(
            positions.rbegin(),
            positions.rend()
        )
    );

    QCOMPARE(positions.front(), 1910);
    QCOMPARE(positions.back(), 1537);

    for (const QRect& rect : env.rects) {
        QCOMPARE(rect.width(), 383);
    }
}

void TestDockController::shortHoverDoesNotExpand() {
    Env env;
    env.dock.setHovered(true);
    env.dock.setHovered(false);
    QTest::qWait(150);

    QVERIFY(env.dock.isCollapsed());
    QVERIFY(env.states.empty());
}

void TestDockController::leavingCollapsesTheOpenPanel() {
    Env env;
    env.openByHover();

    env.states.clear();
    env.rects.clear();

    env.dock.setHovered(false);

    QTRY_VERIFY_WITH_TIMEOUT(
        env.dock.isCollapsed(), 2000
    );

    QCOMPARE(env.dock.progress(), 0.0);

    QCOMPARE(
        env.rects.back(),
        QRect(1910, 270, 383, 540)
    );

    const StateList expected{
        State::SlidingIn,
        State::Collapsed
    };

    QVERIFY(env.states == expected);

    const auto positions = env.positions();

    QVERIFY(
        std::is_sorted(
            positions.begin(),
            positions.end()
        )
    );

    for (const QRect& rect : env.rects) {
        QCOMPARE(rect.width(), 383);
    }
}

void TestDockController::anActiveWindowStillCollapses() {
    Env env;
    env.openByHover();

    env.dock.setActive(true);
    env.dock.setHovered(false);

    QTRY_VERIFY_WITH_TIMEOUT(
        env.dock.isCollapsed(), 2000
    );

    QCOMPARE(env.dock.progress(), 0.0);
}

void TestDockController::lockingKeepsThePanelOpenUntilCollapse() {
    Env env;
    QSignalSpy lockedSpy(&env.dock, &DockController::lockedChanged);
    env.dock.setLocked(true);
    QCOMPARE(lockedSpy.count(), 1);

    env.openByHover();
    env.dock.setHovered(false);
    QTest::qWait(150);
    QVERIFY(env.dock.isExpanded());

    env.dock.collapse();
    QVERIFY(!env.dock.locked());
    QCOMPARE(lockedSpy.count(), 2);
    QTRY_VERIFY_WITH_TIMEOUT(env.dock.isCollapsed(), 2000);
}

void TestDockController::explicitCollapseDoesNotBounceBackWhileHovered() {
    Env env;
    env.openByHover();

    env.dock.collapse();
    QTRY_VERIFY_WITH_TIMEOUT(env.dock.isCollapsed(), 2000);
    QTest::qWait(150);
    QVERIFY(env.dock.isCollapsed());

    env.dock.setHovered(false);
    env.dock.setHovered(true);
    QTRY_VERIFY_WITH_TIMEOUT(env.dock.isExpanded(), 2000);
}

void TestDockController::hoveringDuringSlideInReversesIt() {
    DockSettings settings = fastSettings();
    settings.hoverDelayMs = 10;
    settings.hideDelayMs = 10;
    settings.slideDurationMs = 400;
    Env env(settings);
    env.openByHover();

    env.dock.setHovered(false);
    QTRY_VERIFY_WITH_TIMEOUT(env.dock.state() == State::SlidingIn, 1000);

    env.dock.setHovered(true);
    QTRY_VERIFY_WITH_TIMEOUT(env.dock.isExpanded(), 2000);
    QCOMPARE(env.dock.progress(), 1.0);
}

void TestDockController::collapseDuringSlideOutReverses() {
    DockSettings settings = fastSettings();
    settings.slideDurationMs = 500;

    Env env(settings);

    env.dock.setHovered(true);
    env.dock.expand();

    QTRY_VERIFY_WITH_TIMEOUT(
        env.dock.progress() > 0.0, 1000
    );

    env.dock.collapse();

    QVERIFY(
        env.dock.state() == State::SlidingIn ||
        env.dock.state() == State::Collapsed
    );

    QTRY_VERIFY_WITH_TIMEOUT(
        env.dock.isCollapsed(), 2000
    );

    QCOMPARE(env.dock.progress(), 0.0);

    for (const QRect& rect : env.rects) {
        QCOMPARE(rect.width(), 383);
        QVERIFY(rect.left() >= 1537);
        QVERIFY(rect.left() <= 1910);
    }
}

void TestDockController::layoutChangeRepositionsTheWindow() {
    Env env;
    DockLayout layout = rightLayout();

    env.dock.setLayoutSource(
        [&layout](const DockSettings&) {
            return std::optional<DockLayout>(layout);
        }
    );

    env.openByHover();

    QSignalSpy layoutSpy(
        &env.dock,
        &DockController::layoutChanged
    );

    layout.expanded = QRect(3460, 0, 380, 1080);
    env.dock.refreshLayout();

    QCOMPARE(env.rects.back(), QRect(3460, 0, 380, 1080));
    QCOMPARE(layoutSpy.count(), 1);
    QVERIFY(env.dock.isExpanded());

    layout.edge = DockEdge::Left;
    layout.expanded = QRect(0, 0, 320, 1080);
    env.dock.refreshLayout();

    QCOMPARE(env.rects.back(), QRect(0, 0, 320, 1080));
    QCOMPARE(env.dock.panelWidth(), 320);
    QVERIFY(!env.dock.edgeIsRight());
}

void TestDockController::worksWithoutAnyLayout() {
    DockController dock(fastSettings());
    std::vector<QRect> rects;
    dock.setLayoutSource([](const DockSettings&) { return std::optional<DockLayout>(); });
    dock.setRectSink([&rects](const QRect& rect) { rects.push_back(rect); });
    dock.refreshLayout();

    dock.setHovered(true);
    QTRY_VERIFY_WITH_TIMEOUT(dock.isExpanded(), 2000);

    QVERIFY(rects.empty());
    QCOMPARE(dock.panelWidth(), 0);
    QVERIFY(dock.edgeIsRight());
}

void TestDockController::canMoveAndResizeWithinBounds() {
    Env env;
    env.openByHover();

    env.dock.moveBy(-10000);
    QCOMPARE(env.rects.back().top(), 0);

    env.dock.moveBy(10000);
    QCOMPARE(env.rects.back().bottom(), 1079);

    env.dock.resizeDepthBy(10000);
    QCOMPARE(env.dock.panelWidth(), 383);

    env.dock.resizeDepthBy(-10000);
    QCOMPARE(env.dock.panelWidth(), 383);

    env.dock.resizeLengthBy(10000);
    QCOMPARE(env.dock.panelHeight(), 1080);

    env.dock.resizeLengthBy(-10000);
    QCOMPARE(env.dock.panelHeight(), 270);

    QVERIFY(
        QRect(0, 0, 1920, 1080)
            .contains(env.rects.back())
    );
}

void TestDockController::accumulatesSubpixelDragMovement() {
    Env env;
    env.dock.moveBy(0.4);
    env.dock.moveBy(0.4);
    env.dock.moveBy(0.4);
    QCOMPARE(env.rects.back().top(), 271);
    env.dock.resetMoveRemainder();
    env.dock.moveBy(0.4);
    QCOMPARE(env.rects.back().top(), 271);
}

void TestDockController::supportsHorizontalEdgesAndFixedDepth() {
    Env env;

    env.dock.setLayoutSource(
        [](const DockSettings& settings) {
            DockInput input;

            input.screen = QRect(0, 0, 1920, 1080);
            input.workArea = input.screen;
            input.edge = DockEdge::Bottom;
            input.lengthRatio = settings.lengthRatio;
            input.positionRatio = settings.positionRatio;
            input.stripWidth = settings.stripWidth;

            return DockGeometry::compute(input);
        }
    );

    env.dock.refreshLayout();

    QVERIFY(env.dock.edgeIsBottom());
    QVERIFY(!env.dock.verticalEdge());

    QCOMPARE(
        env.rects.back(),
        QRect(480, 1070, 960, 383)
    );

    env.openByHover();

    env.dock.resizeDepthBy(10000);
    QCOMPARE(env.dock.panelHeight(), 383);

    env.dock.resizeLengthBy(-10000);
    QCOMPARE(env.dock.panelWidth(), 480);

    env.dock.moveBy(-10000);
    QCOMPARE(env.rects.back().left(), 0);

    env.dock.resizeLengthBy(10000);
    QCOMPARE(env.dock.panelWidth(), 1920);
    QCOMPARE(env.dock.panelHeight(), 383);
}

QTEST_GUILESS_MAIN(TestDockController)
#include "test_dock_controller.moc"
