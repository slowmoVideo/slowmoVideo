#ifndef TESTVIDEOINFO_SV_H
#define TESTVIDEOINFO_SV_H

#include <QObject>
#include <QtTest/QtTest>

class TestVideoInfo_sV : public QObject
{
    Q_OBJECT

private slots:
    void testParseHd();
    void testParseSmall();
    void testParseNoVideo();
};

#endif // TESTVIDEOINFO_SV_H
