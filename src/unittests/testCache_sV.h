#ifndef TESTCACHE_SV_H
#define TESTCACHE_SV_H

#include <QObject>
#include <QTemporaryDir>
#include <QtTest/QtTest>

/// Memory and disk tier of the cache, edited flow (spec 005, batch 5b)
class TestCache_sV : public QObject
{
    Q_OBJECT
private slots:
    void init();
    void slotTestLruOrder();
    void slotTestByteAccounting();
    void slotTestConcurrentCompute();
    void slotTestComputeError();
    void slotTestDiskBudgetOrder();
    void slotTestDiskBudgetCurrentProject();
    void slotTestClear();
    void slotTestEditedFlow();

private:
    QTemporaryDir m_dir;
};

#endif // TESTCACHE_SV_H
