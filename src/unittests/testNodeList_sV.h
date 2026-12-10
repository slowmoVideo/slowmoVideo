#ifndef TESTNODELIST_SV_H
#define TESTNODELIST_SV_H

#include <QObject>
#include <QtTest/QtTest>

class TestNodeList_sV : public QObject
{
    Q_OBJECT
private slots:
    void testCurveType();
    void testSnapToGrid();
    void testMoveSnapped();
    void testShiftSnapped();
    void testBezierHandles();
    void testAddBezierNode();
    void testSegmentSpeed();
    void testSetNodePosition();
    void testSetNodes();
};

#endif // TESTNODELIST_SV_H
