#ifndef TESTINTERPOLATION_SV_H
#define TESTINTERPOLATION_SV_H

#include <QObject>
#include <QTemporaryDir>
#include <QtTest/QtTest>

/// Interpolation core and modes (spec 006, batch 6a)
class TestInterpolation_sV : public QObject
{
    Q_OBJECT
private slots:
    void slotTestKnownShift();
    void slotTestMovingSquare();
    void slotTestBlendNearest();
    void slotTestWholeFrameAndRange();
    void slotTestModeNames();
    void slotTestOldProjects_data();
    void slotTestOldProjects();
    void slotTestEditedFlow();
    void slotTestPlaybackPositions();
    void slotTestPreviewInterpolator();

private:
    QTemporaryDir m_dir;
};

#endif // TESTINTERPOLATION_SV_H
