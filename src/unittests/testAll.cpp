#include "testFlowField_sV.h"
#include "testFlowRW_sV.h"
#include "testIntMatrix_sV.h"
#include "testXmlProjectRW_sV.h"
#include "testVector_sV.h"
#include "testDefs_sV.h"
#include "testShutterFunction_sV.h"
#include "testProject_sV.h"
#include "testNodeList_sV.h"
#include "testMediaSink_sV.h"
#include "testCacheLocation_sV.h"
#include "testCache_sV.h"
#include "testInterpolation_sV.h"
#include "testRender_sV.h"
#include "testBitDepth_sV.h"
#include "testMediaSource_sV.h"
#include "testPreviewLoader_sV.h"
#include "testRecentProjects_sV.h"

#include <QtTest/QtTest>
#include <QCoreApplication>
#include <QStandardPaths>

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    // Caches and settings in ~/.qttest instead of the user's (QTest does not do this when
    // several test objects run from one main)
    QStandardPaths::setTestModeEnabled(true);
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

    TestMediaSink_sV mediaSink;
    status |= QTest::qExec(&mediaSink);

    TestCacheLocation_sV cacheLocation;
    status |= QTest::qExec(&cacheLocation);

    TestCache_sV cache;
    status |= QTest::qExec(&cache);

    TestInterpolation_sV interpolation;
    status |= QTest::qExec(&interpolation);

    TestRender_sV render;
    status |= QTest::qExec(&render);

    TestBitDepth_sV bitDepth;
    status |= QTest::qExec(&bitDepth);

    TestMediaSource_sV media;
    status |= QTest::qExec(&media);

    TestPreviewLoader_sV previewLoader;
    status |= QTest::qExec(&previewLoader);

    TestRecentProjects_sV recentProjects;
    status |= QTest::qExec(&recentProjects);

    return status;
}
