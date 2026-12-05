#ifndef TESTMEDIASINK_SV_H
#define TESTMEDIASINK_SV_H

#include <QObject>
#include <QTemporaryDir>
#include <QtTest/QtTest>

/// Encoding with MediaSink_sV (spec 004, batch 4b)
class TestMediaSink_sV : public QObject
{
    Q_OBJECT
private slots:
    void slotTestPresets();
    void slotTestPresetIds();
    void slotTestParseOptions();
    void slotTestFitsContainer();
    void slotTestRoundTrip_data();
    void slotTestRoundTrip();
    void slotTestRationalRate();
    void slotTestOddSize();
    void slotTestOptionsApplied();
    void slotTestErrors();
    void slotTestResumeJoin_data();
    void slotTestResumeJoin();

private:
    QTemporaryDir m_dir;
};

#endif // TESTMEDIASINK_SV_H
