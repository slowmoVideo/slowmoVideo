#include "testNodeList_sV.h"

#include "../project/nodeList_sV.h"

void TestNodeList_sV::testCurveType()
{
    NodeList_sV nodes;

    nodes.add(Node_sV(0, 1));
    nodes.add(Node_sV(2, 1));
    nodes.add(Node_sV(4, 1));
    nodes.setCurveType(1, CurveType_Bezier);
    QVERIFY(nodes.at(0).rightCurveType() == CurveType_Bezier);
    QVERIFY(nodes.at(1).rightCurveType() == CurveType_Linear);
    nodes.setCurveType(3, CurveType_Bezier);
    QVERIFY(nodes.at(0).rightCurveType() == CurveType_Bezier);
    QVERIFY(nodes.at(1).rightCurveType() == CurveType_Bezier);

    nodes.add(Node_sV(1,1));
    QVERIFY(nodes.at(0).rightCurveType() == CurveType_Linear);
    QVERIFY(nodes.at(1).rightCurveType() == CurveType_Linear);
    QVERIFY(nodes.at(2).rightCurveType() == CurveType_Bezier);
}

namespace {
bool onGrid(qreal t, double fps)
{
    return qAbs(t*fps - qRound64(t*fps)) < 1e-6;
}
}

void TestNodeList_sV::testSnapToGrid()
{
    NodeList_sV nodes;
    nodes.setMaxY(9.99);
    QCOMPARE(nodes.snapX(0.123), 0.123); // No grid yet
    nodes.setSnapFps(25, 30);
    QVERIFY(qAbs(nodes.snapX(0.123) - 0.12) < 1e-12);
    QVERIFY(qAbs(nodes.snapY(0.123) - 4/30.0) < 1e-12);
    // The last whole source frame before maxY (299/30 = 9.9667)
    QVERIFY(qAbs(nodes.snapY(9.99) - 299/30.0) < 1e-12);
    QCOMPARE(nodes.snapY(-1), 0.0);

    // NTSC frame rate
    nodes.setSnapFps(30000/1001.0, 0);
    QVERIFY(onGrid(nodes.snapX(5.4321), 30000/1001.0));
}

void TestNodeList_sV::testMoveSnapped()
{
    NodeList_sV nodes;
    nodes.setMaxY(10);
    nodes.setSnapFps(25, 30);
    nodes.add(Node_sV(0, 0));
    nodes.add(Node_sV(2, 1));
    nodes.add(Node_sV(4, 2));

    nodes.select(&nodes.at(1));
    nodes.moveSelected(Node_sV(0.013, 0.021), true, &nodes.at(1));
    nodes.confirmMove();
    QVERIFY(onGrid(nodes.at(1).x(), 25));
    QVERIFY(onGrid(nodes.at(1).y(), 30));
    QVERIFY(nodes.at(1).x() != 2 || nodes.at(1).y() != 1);

    // Without snapping, the node goes exactly where it is moved
    nodes.moveSelected(Node_sV(0.013, 0.021), false);
    nodes.confirmMove();
    QVERIFY(!onGrid(nodes.at(1).x(), 25));

    // Moving beyond the next node stops before it, still on the grid
    nodes.moveSelected(Node_sV(10, 0), false);
    nodes.abortMove();
    nodes.setNodePosition(1, 2, 1);
    nodes.moveSelected(Node_sV(10, 20), true);
    nodes.confirmMove();
    QVERIFY(nodes.at(1).x() < nodes.at(2).x() - nodes.minDist() + 1e-9);
    QVERIFY(onGrid(nodes.at(1).x(), 25));
    QVERIFY(onGrid(nodes.at(1).y(), 30));
    QVERIFY(nodes.at(1).y() <= 10);
    QVERIFY(nodes.validate());
}

void TestNodeList_sV::testShiftSnapped()
{
    NodeList_sV nodes;
    nodes.setMaxY(10);
    nodes.setSnapFps(25, 0);
    nodes.add(Node_sV(0, 0));
    nodes.add(Node_sV(2, 1));
    nodes.add(Node_sV(4, 2));
    nodes.shift(1, 0.537, true);
    nodes.confirmMove();
    QVERIFY(onGrid(nodes.at(1).x(), 25));
    QVERIFY(onGrid(nodes.at(2).x(), 25));
    QVERIFY(qAbs(nodes.at(2).x() - nodes.at(1).x() - 2) < 1e-9);
}

void TestNodeList_sV::testBezierHandles()
{
    NodeList_sV nodes;
    nodes.setMaxY(10);
    nodes.add(Node_sV(0, 0));
    nodes.add(Node_sV(3, 6));
    nodes.setCurveType(1, CurveType_Bezier);
    QVERIFY(QPointF(nodes.at(0).rightNodeHandle()) == QPointF(1, 2));
    QVERIFY(QPointF(nodes.at(1).leftNodeHandle()) == QPointF(-1, -2));
    // The curve stays straight
    QVERIFY(qAbs(nodes.sourceTime(1.5) - 3) < 1e-6);

    // Switching to Bézier again keeps edited handles
    nodes.moveHandle(&nodes.at(0).rightNodeHandle(), Node_sV(1.5, 0));
    nodes.setCurveType(1, CurveType_Bezier);
    QVERIFY(QPointF(nodes.at(0).rightNodeHandle()) == QPointF(1.5, 0));

    nodes.resetHandle(0, false);
    QVERIFY(QPointF(nodes.at(0).rightNodeHandle()) == QPointF(1, 2));
}

void TestNodeList_sV::testAddBezierNode()
{
    NodeList_sV nodes;
    nodes.setMaxY(10);
    nodes.add(Node_sV(0, 0));
    nodes.add(Node_sV(3, 3));
    Node_sV node(6, 3);
    node.setLeftCurveType(CurveType_Bezier);
    node.setRightCurveType(CurveType_Bezier);
    nodes.add(node);
    QVERIFY(nodes.at(1).rightCurveType() == CurveType_Bezier);
    QVERIFY(QPointF(nodes.at(1).rightNodeHandle()) == QPointF(1, 0));
    QVERIFY(QPointF(nodes.at(2).leftNodeHandle()) == QPointF(-1, 0));
    QVERIFY(nodes.at(0).rightCurveType() == CurveType_Linear);

    // Loading a project keeps the stored handles
    NodeList_sV loaded;
    loaded.setMaxY(10);
    Node_sV a(0, 0);
    a.setRightCurveType(CurveType_Bezier);
    a.setRightNodeHandle(0.5, 0.25);
    Node_sV b(3, 3);
    b.setLeftCurveType(CurveType_Bezier);
    b.setLeftNodeHandle(-0.2, 0);
    loaded.add(a, false);
    loaded.add(b, false);
    QVERIFY(QPointF(loaded.at(0).rightNodeHandle()) == QPointF(0.5, 0.25));
    QVERIFY(QPointF(loaded.at(1).leftNodeHandle()) == QPointF(-0.2, 0));
}

void TestNodeList_sV::testSegmentSpeed()
{
    NodeList_sV nodes;
    nodes.setMaxY(10);
    nodes.add(Node_sV(0, 0.5));
    nodes.add(Node_sV(8, 4));
    QCOMPARE(nodes.setSegmentSpeed(0, 0.125), 0.125);
    QCOMPARE(nodes.at(1).y(), 1.5);
    QCOMPARE(nodes.segmentSpeed(0), 0.125);

    const QPair<qreal, qreal> range = nodes.speedRange(0);
    QCOMPARE(range.first, -0.5/8);
    QCOMPARE(range.second, 9.5/8);
    QCOMPARE(nodes.setSegmentSpeed(0, 5), 9.5/8);
    QCOMPARE(nodes.at(1).y(), 10.0);
    QCOMPARE(nodes.setSegmentSpeed(0, -1), -0.5/8);
    QCOMPARE(nodes.at(1).y(), 0.0);
}

void TestNodeList_sV::testSetNodePosition()
{
    NodeList_sV nodes;
    nodes.setMaxY(10);
    nodes.add(Node_sV(0, 0));
    nodes.add(Node_sV(2, 1));
    nodes.add(Node_sV(4, 2));
    const QPair<qreal, qreal> range = nodes.xRange(1);
    QVERIFY(qAbs(range.first - nodes.minDist()) < 1e-6);
    QVERIFY(qAbs(range.second - (4 - nodes.minDist())) < 1e-6);

    nodes.setNodePosition(1, 3, 5);
    QCOMPARE(nodes.at(1).x(), 3.0);
    QCOMPARE(nodes.at(1).y(), 5.0);
    nodes.setNodePosition(1, 7, 20);
    QCOMPARE(nodes.at(1).x(), range.second);
    QCOMPARE(nodes.at(1).y(), 10.0);
    QVERIFY(nodes.validate());
}

void TestNodeList_sV::testSetNodes()
{
    NodeList_sV nodes;
    nodes.setMaxY(10);
    nodes.add(Node_sV(0, 0));
    nodes.add(Node_sV(2, 1));
    const QList<Node_sV> two = nodes.nodes();
    nodes.add(Node_sV(4, 2));
    QCOMPARE(nodes.segments()->size(), 2);
    nodes.setNodes(two);
    QCOMPARE(nodes.size(), 2);
    QCOMPARE(nodes.segments()->size(), 1);
    QCOMPARE(nodes.at(1).x(), 2.0);
    // Handles point to their own node after copying
    QVERIFY(nodes.at(1).leftNodeHandle().parentNode() == &nodes.at(1));
}
