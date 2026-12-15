#include <QtTest>
#include "platform/win/DockGeometry.h"

using namespace notebar;

namespace {

const QRect full(0, 0, 1920, 1080);

DockInput input(DockEdge edge) {
    DockInput i;
    i.screen = full;
    i.workArea = full;
    i.edge = edge;
    return i;
}

}

class TestDockGeometry : public QObject {
    Q_OBJECT

private slots:
    void supportsAllEdgesAndBounds();
    void leavesAnEightToTwelvePixelFlap();
    void respectsWorkArea();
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

    QCOMPARE(right->expanded, QRect(1537, 270, 383, 540));
    QCOMPARE(left->expanded, QRect(0, 270, 383, 540));
    QCOMPARE(top->expanded, QRect(480, 0, 960, 383));
    QCOMPARE(bottom->expanded, QRect(480, 697, 960, 383));
}

void TestDockGeometry::leavesAnEightToTwelvePixelFlap() {
    for (DockEdge edge : {
        DockEdge::Left,
        DockEdge::Right,
        DockEdge::Top,
        DockEdge::Bottom
    }) {
        const auto layout = DockGeometry::compute(input(edge));

        QVERIFY(layout);
        QVERIFY(layout->stripWidth >= 8);
        QVERIFY(layout->stripWidth <= 12);

        const QRect collapsed =
            DockGeometry::rectAt(*layout, 0.0);

        const QRect visible = collapsed.intersected(full);

        QCOMPARE(collapsed.size(), layout->expanded.size());

        QCOMPARE(
            isVerticalEdge(edge)
                ? visible.width()
                : visible.height(),
            layout->stripWidth
        );
    }
}

void TestDockGeometry::respectsWorkArea() {
    DockInput i = input(DockEdge::Right);
    i.workArea = QRect(0, 0, 1920, 1040);

    const auto layout = DockGeometry::compute(i);

    QVERIFY(layout);
    QVERIFY(i.workArea.contains(layout->expanded));

    QCOMPARE(
        layout->expanded,
        QRect(1537, 260, 383, 520)
    );
}

void TestDockGeometry::clampsRatiosAndPosition() {
    DockInput i = input(DockEdge::Right);

    i.depthRatio = 0.01;
    i.lengthRatio = 0.01;
    i.positionRatio = -10;

    auto layout = DockGeometry::compute(i);

    QVERIFY(layout);

    QCOMPARE(layout->expanded.width(), 383);
    QCOMPARE(layout->expanded.height(), 270);
    QCOMPARE(layout->expanded.top(), 0);

    i.depthRatio = 0.99;
    i.lengthRatio = 2;
    i.positionRatio = 10;

    layout = DockGeometry::compute(i);

    QVERIFY(layout);

    QCOMPARE(layout->expanded.width(), 383);
    QCOMPARE(layout->expanded.height(), 1080);
    QCOMPARE(layout->expanded.top(), 0);
}

void TestDockGeometry::interpolatesAlongTheCorrectAxis() {
    const auto right =
        DockGeometry::compute(input(DockEdge::Right));

    QVERIFY(right);

    QCOMPARE(
        DockGeometry::rectAt(*right, 0.0),
        QRect(1910, 270, 383, 540)
    );

    QCOMPARE(
        DockGeometry::rectAt(*right, 0.5),
        QRect(1724, 270, 383, 540)
    );

    QCOMPARE(
        DockGeometry::rectAt(*right, 1.0),
        right->expanded
    );

    const auto bottom =
        DockGeometry::compute(input(DockEdge::Bottom));

    QVERIFY(bottom);

    QCOMPARE(
        DockGeometry::rectAt(*bottom, 0.0),
        QRect(480, 1070, 960, 383)
    );

    QCOMPARE(
        DockGeometry::rectAt(*bottom, 1.0),
        bottom->expanded
    );
}

void TestDockGeometry::detectsHorizontalAndVerticalSharedEdges() {
    const QRect a(0, 0, 1920, 1080);
    const QRect right(1920, 0, 1920, 1080);
    const QRect below(0, 1080, 1920, 1080);

    QVERIFY(
        DockGeometry::isEdgeShared(
            a, DockEdge::Right, {right}
        )
    );

    QVERIFY(
        DockGeometry::isEdgeShared(
            a, DockEdge::Bottom, {below}
        )
    );

    QVERIFY(
        !DockGeometry::isEdgeShared(
            a, DockEdge::Left, {right}
        )
    );

    QVERIFY(
        DockGeometry::chooseEdge(
            a, {right}, DockEdge::Right
        ) == DockEdge::Left
    );
}

QTEST_APPLESS_MAIN(TestDockGeometry)

#include "test_dock_geometry.moc"