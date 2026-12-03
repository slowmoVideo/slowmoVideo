#ifndef TESTFLOWRW_SV_H
#define TESTFLOWRW_SV_H

#include <QObject>
#include <QtTest/QtTest>

class TestFlowRW_sV : public QObject
{
    Q_OBJECT

private slots:
    void testWriteAndRead();
    void testWriteAndReadFail();
    void testV2RoundTrip();
    void testV2HalfPrecision();
    void testV2Damaged();
    void testV2Truncated();
    void testDefaultIsV2();

};

#endif // TESTFLOWRW_SV_H
