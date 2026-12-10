#include <QtTest>

#include "platform/win/DockGeometry.h"

using namespace notebar;

namespace {

const QRect kFull(0, 0, 1920, 1080);

DockInput makeInput(const QRect& screen, const QRect& workArea, DockEdge edge = DockEdge::Right) {
    DockInput input;
    input.screen = screen;
    input.workArea = workArea;
    input.edge = edge;
    input.panelWidth = 380;
    input.stripWidth = 4;
    input.panelHeightRatio = 0.75;
    return input;
}

} // namespace

class TestDockGeometry : public QObject {
    Q_OBJECT

private slots:
    void rightEdgeOnFullScreen();
    void leftEdgeOnFullScreen();
    void visibleTaskbarShrinksTheWorkArea();
    void autoHideTaskbarOnTheDockEdgeLeavesAGap();
    void autoHideTaskbarOnTopAndBottomShortensThePanel();
    void autoHideOnTheOppositeSideIsIgnored();
    void clampsPanelAndStripWidth();
    void clampsPanelHeightAndPosition();
    void worksOnSecondaryAndNegativeMonitors();
    void emptyWorkAreaFallsBackToTheScreen();
    void rejectsEmptyScreen();
    void rectAtInterpolatesWidthAndKeepsTheEdge();
    void rectAtClampsProgress();
    void detectsSharedEdgesBetweenMonitors();
    void choosesAnEdgeAwayFromOtherMonitors();
};

void TestDockGeometry::rightEdgeOnFullScreen() {
    const std::optional<DockLayout> layout = DockGeometry::compute(makeInput(kFull, kFull));

    QVERIFY(layout.has_value());
    QCOMPARE(layout->expanded, QRect(1540, 135, 380, 810));
    QCOMPARE(layout->stripWidth, 4);
    QVERIFY(layout->edge == DockEdge::Right);
}

void TestDockGeometry::leftEdgeOnFullScreen() {
    const std::optional<DockLayout> layout =
        DockGeometry::compute(makeInput(kFull, kFull, DockEdge::Left));

    QVERIFY(layout.has_value());
    QCOMPARE(layout->expanded, QRect(0, 135, 380, 810));
    QVERIFY(layout->edge == DockEdge::Left);
}

void TestDockGeometry::visibleTaskbarShrinksTheWorkArea() {
    // Панель завдань унизу: панель нижче неї не заходить.
    auto bottom = DockGeometry::compute(makeInput(kFull, QRect(0, 0, 1920, 1040)));
    QVERIFY(bottom.has_value());
    QCOMPARE(bottom->expanded, QRect(1540, 130, 380, 780));

    // Панель завдань справа: смужка стає поруч із нею.
    auto right = DockGeometry::compute(makeInput(kFull, QRect(0, 0, 1880, 1080)));
    QVERIFY(right.has_value());
    QCOMPARE(right->expanded, QRect(1500, 135, 380, 810));

    // Панель завдань зліва, панель теж зліва.
    auto left = DockGeometry::compute(makeInput(kFull, QRect(40, 0, 1880, 1080), DockEdge::Left));
    QVERIFY(left.has_value());
    QCOMPARE(left->expanded, QRect(40, 135, 380, 810));
}

void TestDockGeometry::autoHideTaskbarOnTheDockEdgeLeavesAGap() {
    DockInput right = makeInput(kFull, kFull, DockEdge::Right);
    right.autoHide.right = true;
    const auto rightLayout = DockGeometry::compute(right);
    QVERIFY(rightLayout.has_value());
    QCOMPARE(rightLayout->expanded, QRect(1538, 135, 380, 810)); // 2 px до краю екрана

    DockInput left = makeInput(kFull, kFull, DockEdge::Left);
    left.autoHide.left = true;
    const auto leftLayout = DockGeometry::compute(left);
    QVERIFY(leftLayout.has_value());
    QCOMPARE(leftLayout->expanded, QRect(2, 135, 380, 810));
}

void TestDockGeometry::autoHideTaskbarOnTopAndBottomShortensThePanel() {
    DockInput top = makeInput(kFull, kFull);
    top.autoHide.top = true;
    QCOMPARE(DockGeometry::compute(top)->expanded, QRect(1540, 137, 380, 808));

    DockInput bottom = makeInput(kFull, kFull);
    bottom.autoHide.bottom = true;
    QCOMPARE(DockGeometry::compute(bottom)->expanded, QRect(1540, 135, 380, 808));

    DockInput both = makeInput(kFull, kFull);
    both.autoHide.top = true;
    both.autoHide.bottom = true;
    QCOMPARE(DockGeometry::compute(both)->expanded, QRect(1540, 137, 380, 807));
}

void TestDockGeometry::autoHideOnTheOppositeSideIsIgnored() {
    DockInput input = makeInput(kFull, kFull, DockEdge::Right);
    input.autoHide.left = true; // панель завдань, що ховається, з протилежного боку
    const auto layout = DockGeometry::compute(input);

    QVERIFY(layout.has_value());
    QCOMPARE(layout->expanded, QRect(1540, 135, 380, 810));
}

void TestDockGeometry::clampsPanelAndStripWidth() {
    // Панель не ширша за половину робочої області.
    const QRect small(0, 0, 500, 400);
    const auto narrow = DockGeometry::compute(makeInput(small, small));
    QVERIFY(narrow.has_value());
    QCOMPARE(narrow->expanded, QRect(250, 50, 250, 300));

    DockInput wide = makeInput(kFull, kFull);
    wide.stripWidth = 1000; // смужка не ширша за панель
    QCOMPARE(DockGeometry::compute(wide)->stripWidth, 380);

    DockInput thin = makeInput(kFull, kFull);
    thin.stripWidth = 0; // і не тонша за піксель
    QCOMPARE(DockGeometry::compute(thin)->stripWidth, 1);
}

void TestDockGeometry::clampsPanelHeightAndPosition() {
    DockInput input = makeInput(kFull, kFull);
    input.panelHeightRatio = 0.01;
    input.positionRatio = -5.0;
    auto layout = DockGeometry::compute(input);
    QVERIFY(layout.has_value());
    QCOMPARE(layout->expanded, QRect(1540, 0, 380, 270));

    input.panelHeightRatio = 0.99;
    input.positionRatio = 5.0;
    layout = DockGeometry::compute(input);
    QVERIFY(layout.has_value());
    QCOMPARE(layout->expanded, QRect(1540, 270, 380, 810));
}

void TestDockGeometry::worksOnSecondaryAndNegativeMonitors() {
    const QRect secondary(1920, 0, 1920, 1080);
    const auto onSecondary = DockGeometry::compute(makeInput(secondary, secondary));
    QVERIFY(onSecondary.has_value());
    QCOMPARE(onSecondary->expanded, QRect(3460, 135, 380, 810));

    // Монітор ліворуч від основного має від'ємні координати.
    const QRect leftMonitor(-1920, 0, 1920, 1080);
    const auto onLeft = DockGeometry::compute(makeInput(leftMonitor, leftMonitor));
    QVERIFY(onLeft.has_value());
    QCOMPARE(onLeft->expanded, QRect(-380, 135, 380, 810));
}

void TestDockGeometry::emptyWorkAreaFallsBackToTheScreen() {
    const auto layout = DockGeometry::compute(makeInput(kFull, QRect()));

    QVERIFY(layout.has_value());
    QCOMPARE(layout->expanded, QRect(1540, 135, 380, 810));
}

void TestDockGeometry::rejectsEmptyScreen() {
    QVERIFY(!DockGeometry::compute(makeInput(QRect(), QRect())).has_value());
}

void TestDockGeometry::rectAtInterpolatesWidthAndKeepsTheEdge() {
    const DockLayout right = *DockGeometry::compute(makeInput(kFull, kFull, DockEdge::Right));
    QCOMPARE(DockGeometry::rectAt(right, 0.0), QRect(1916, 135, 4, 810));
    QCOMPARE(DockGeometry::rectAt(right, 0.5), QRect(1728, 135, 192, 810));
    QCOMPARE(DockGeometry::rectAt(right, 1.0), QRect(1540, 135, 380, 810));

    // Правий край нерухомий на всіх кроках.
    for (double progress = 0.0; progress <= 1.0; progress += 0.1) {
        QCOMPARE(DockGeometry::rectAt(right, progress).right(), 1919);
    }

    const DockLayout left = *DockGeometry::compute(makeInput(kFull, kFull, DockEdge::Left));
    QCOMPARE(DockGeometry::rectAt(left, 0.0), QRect(0, 135, 4, 810));
    QCOMPARE(DockGeometry::rectAt(left, 0.5), QRect(0, 135, 192, 810));
    QCOMPARE(DockGeometry::rectAt(left, 1.0), QRect(0, 135, 380, 810));
}

void TestDockGeometry::rectAtClampsProgress() {
    const DockLayout layout = *DockGeometry::compute(makeInput(kFull, kFull));

    QCOMPARE(DockGeometry::rectAt(layout, -1.0), DockGeometry::rectAt(layout, 0.0));
    QCOMPARE(DockGeometry::rectAt(layout, 7.0), DockGeometry::rectAt(layout, 1.0));
}

void TestDockGeometry::detectsSharedEdgesBetweenMonitors() {
    const QRect a(0, 0, 1920, 1080);
    const QRect b(1920, 0, 1920, 1080);

    QVERIFY(DockGeometry::isEdgeShared(a, DockEdge::Right, {b}));
    QVERIFY(!DockGeometry::isEdgeShared(a, DockEdge::Left, {b}));
    QVERIFY(DockGeometry::isEdgeShared(b, DockEdge::Left, {a}));
    QVERIFY(!DockGeometry::isEdgeShared(b, DockEdge::Right, {a}));

    // Монітор по діагоналі чи значно далі краю не межує.
    QVERIFY(!DockGeometry::isEdgeShared(a, DockEdge::Right, {QRect(1920, 2000, 1920, 1080)}));
    QVERIFY(!DockGeometry::isEdgeShared(a, DockEdge::Right, {QRect(2020, 0, 1920, 1080)}));

    // Розбіжність у піксель через округлення DPI допустима.
    QVERIFY(DockGeometry::isEdgeShared(a, DockEdge::Right, {QRect(1921, 0, 1920, 1080)}));

    QVERIFY(!DockGeometry::isEdgeShared(a, DockEdge::Right, {}));
}

void TestDockGeometry::choosesAnEdgeAwayFromOtherMonitors() {
    const QRect a(0, 0, 1920, 1080);
    const QRect b(1920, 0, 1920, 1080);
    const QRect c(3840, 0, 1920, 1080);

    // Один монітор.
    QVERIFY(DockGeometry::chooseEdge(a, {}, DockEdge::Right) == DockEdge::Right);

    // Два монітори: на лівому права сторона спільна, тож береться ліва.
    QVERIFY(DockGeometry::chooseEdge(a, {b}, DockEdge::Right) == DockEdge::Left);
    // На правому права сторона вільна.
    QVERIFY(DockGeometry::chooseEdge(b, {a}, DockEdge::Right) == DockEdge::Right);

    // Середній із трьох: обидві сторони спільні, лишається бажана.
    QVERIFY(DockGeometry::chooseEdge(b, {a, c}, DockEdge::Right) == DockEdge::Right);
    QVERIFY(DockGeometry::chooseEdge(b, {a, c}, DockEdge::Left) == DockEdge::Left);
}

QTEST_APPLESS_MAIN(TestDockGeometry)
#include "test_dock_geometry.moc"
