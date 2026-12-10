#ifndef TESTCACHELOCATION_SV_H
#define TESTCACHELOCATION_SV_H

#include <QObject>
#include <QtTest/QtTest>

/// Project ID and cache location (spec 005, batch 5a)
class TestCacheLocation_sV : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase();
    void cleanupTestCase();
    void slotTestRoot();
    void slotTestProjectId();
    void slotTestIdOfOldProject();
    void slotTestPathLayout();
    void slotTestFingerprint();
    void slotTestMovedProject();
    void slotTestMovedProjectWithCacheNextToIt();
    void slotTestOptionMovesCache();
    void slotTestOptionNotSaved();
    void slotTestSaveAs();
    void slotTestOldCacheFolders();
};

#endif // TESTCACHELOCATION_SV_H
