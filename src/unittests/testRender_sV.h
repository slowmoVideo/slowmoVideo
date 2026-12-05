#ifndef TESTRENDER_SV_H
#define TESTRENDER_SV_H

#include <QObject>
#include <QTemporaryDir>
#include <QtTest/QtTest>

/// Parallel rendering: queue, reorder buffer, workers, stopping (spec 006, batch 6b)
class TestRender_sV : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase();
    void slotTestReorderBuffer();
    void slotTestWorkQueueClose();
    void slotTestFlowComputedOnce();
    void slotTestWorkersSameOutput_data();
    void slotTestWorkersSameOutput();
    void slotTestStopFlag();
    void slotTestStopRender();
    void slotTestShutterPresetWeights();
    void slotTestShutterPresetLength();
    void slotTestTrailWeights();

private:
    QTemporaryDir m_dir;
    QString m_clip;
};

#endif // TESTRENDER_SV_H
