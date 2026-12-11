#include <QtTest>
#include "platform/win/DockGeometry.h"
using namespace notebar;
namespace {
const QRect full(0, 0, 1920, 1080);
DockInput input(DockEdge edge) { DockInput i; i.screen = full; i.workArea = full; i.edge = edge; return i; }
}
class TestDockGeometry : public QObject {
    Q_OBJECT
private slots:
    void supportsAllEdgesAndBounds();
    void leavesAnEightToTwelvePixelFlap();
    void autoHideOffsetsDockedEdge();
    void clampsRatiosAndPosition();
    void interpolatesAlongTheCorrectAxis();
    void detectsHorizontalAndVerticalSharedEdges();
};
void TestDockGeometry::supportsAllEdgesAndBounds() {
    const auto right = DockGeometry::compute(input(DockEdge::Right));
    const auto left = DockGeometry::compute(input(DockEdge::Left));
    const auto top = DockGeometry::compute(input(DockEdge::Top));
    const auto bottom = DockGeometry::compute(input(DockEdge::Bottom));
    QVERIFY(right && left && top && bottom);
    QCOMPARE(right->expanded, QRect(1344, 270, 576, 540));
    QCOMPARE(left->expanded, QRect(0, 270, 576, 540));
    QCOMPARE(top->expanded, QRect(480, 0, 960, 324));
    QCOMPARE(bottom->expanded, QRect(480, 756, 960, 324));
}
void TestDockGeometry::leavesAnEightToTwelvePixelFlap() {
    for (DockEdge edge : {DockEdge::Left, DockEdge::Right, DockEdge::Top, DockEdge::Bottom}) {
        const auto layout = DockGeometry::compute(input(edge));
        QVERIFY(layout);
        QVERIFY(layout->stripWidth >= 8 && layout->stripWidth <= 12);
        const QRect collapsed = DockGeometry::rectAt(*layout, 0);
        QCOMPARE(isVerticalEdge(edge) ? collapsed.width() : collapsed.height(), layout->stripWidth);
    }
}
void TestDockGeometry::autoHideOffsetsDockedEdge() {
    for (DockEdge edge : {DockEdge::Left, DockEdge::Right, DockEdge::Top, DockEdge::Bottom}) {
        DockInput i = input(edge);
        if (edge == DockEdge::Left) i.autoHide.left = true;
        if (edge == DockEdge::Right) i.autoHide.right = true;
        if (edge == DockEdge::Top) i.autoHide.top = true;
        if (edge == DockEdge::Bottom) i.autoHide.bottom = true;
        const auto layout = DockGeometry::compute(i);
        QVERIFY(layout);
        switch (edge) {
        case DockEdge::Left: QCOMPARE(layout->expanded.left(), 2); break;
        case DockEdge::Right: QCOMPARE(layout->expanded.right(), 1917); break;
        case DockEdge::Top: QCOMPARE(layout->expanded.top(), 2); break;
        case DockEdge::Bottom: QCOMPARE(layout->expanded.bottom(), 1077); break;
        }
    }
}
void TestDockGeometry::clampsRatiosAndPosition() {
    DockInput i = input(DockEdge::Right);
    i.depthRatio = 0.01; i.lengthRatio = 0.01; i.positionRatio = -10;
    auto layout = DockGeometry::compute(i);
    QVERIFY(layout);
    QCOMPARE(layout->expanded.width(), 480);
    QCOMPARE(layout->expanded.height(), 270);
    QCOMPARE(layout->expanded.top(), 0);
    i.depthRatio = 0.99; i.lengthRatio = 2; i.positionRatio = 10;
    layout = DockGeometry::compute(i);
    QCOMPARE(layout->expanded.width(), 1440);
    QCOMPARE(layout->expanded.height(), 1080);
    QCOMPARE(layout->expanded.top(), 0);
}
void TestDockGeometry::interpolatesAlongTheCorrectAxis() {
    const auto right = DockGeometry::compute(input(DockEdge::Right));
    QCOMPARE(DockGeometry::rectAt(*right, 0.0), QRect(1910, 270, 10, 540));
    QCOMPARE(DockGeometry::rectAt(*right, 0.5), QRect(1627, 270, 293, 540));
    const auto bottom = DockGeometry::compute(input(DockEdge::Bottom));
    QCOMPARE(DockGeometry::rectAt(*bottom, 0.0), QRect(480, 1070, 960, 10));
    QCOMPARE(DockGeometry::rectAt(*bottom, 1.0), bottom->expanded);
}
void TestDockGeometry::detectsHorizontalAndVerticalSharedEdges() {
    const QRect a(0, 0, 1920, 1080), right(1920, 0, 1920, 1080), below(0, 1080, 1920, 1080);
    QVERIFY(DockGeometry::isEdgeShared(a, DockEdge::Right, {right}));
    QVERIFY(DockGeometry::isEdgeShared(a, DockEdge::Bottom, {below}));
    QVERIFY(!DockGeometry::isEdgeShared(a, DockEdge::Left, {right}));
    QVERIFY(DockGeometry::chooseEdge(a, {right}, DockEdge::Right) == DockEdge::Left);
}
QTEST_APPLESS_MAIN(TestDockGeometry)
#include "test_dock_geometry.moc"
