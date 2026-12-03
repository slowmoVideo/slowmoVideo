#include "testFlowField_sV.h"
#include "testFlowRW_sV.h"
#include "testIntMatrix_sV.h"
#include "testXmlProjectRW_sV.h"
#include "testVector_sV.h"
#include "testDefs_sV.h"
#include "testShutterFunction_sV.h"
#include "testProject_sV.h"
#include "testNodeList_sV.h"
#include "testVideoInfo_sV.h"
#include "testAvconvInfo_sV.h"
#include "testCacheLocation_sV.h"

#include <QtTest/QtTest>
#include <QCoreApplication>

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    int status = 0;

    TestFlowRW_sV flowRW;
    status |= QTest::qExec(&flowRW);

    TestFlowField_sV flowField;
    status |= QTest::qExec(&flowField);

    TestIntMatrix_sV intMatrix;
    status |= QTest::qExec(&intMatrix);

    TestXmlProjectRW_sV xmlRW;
    status |= QTest::qExec(&xmlRW);

    TestVector_sV vector;
    status |= QTest::qExec(&vector);

    TestDefs_sV defs;
    status |= QTest::qExec(&defs);

    TestShutterFunction_sV shutter;
    status |= QTest::qExec(&shutter);

    TestProject_sV project;
    status |= QTest::qExec(&project);

    TestNodeList_sV nodes;
    status |= QTest::qExec(&nodes);

    TestVideoInfo_sV videoInfo;
    status |= QTest::qExec(&videoInfo);

    TestAvconvInfo_sV avconvInfo;
    status |= QTest::qExec(&avconvInfo);

    TestCacheLocation_sV cacheLocation;
    status |= QTest::qExec(&cacheLocation);

    return status;
}
