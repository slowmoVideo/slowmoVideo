#ifndef TESTMEDIASOURCE_SV_H
#define TESTMEDIASOURCE_SV_H

#include <QObject>
#include <QTemporaryDir>
#include <QtTest/QtTest>

/// MediaInfo, frame index, MediaSource and proxy (spec 004, batch 4a).
/// Test clips are generated with the ffmpeg program.
class TestMediaSource_sV : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase();
    void slotTestInfo();
    void slotTestRotation();
    void slotTestFramesMatchFfmpeg();
    void slotTestSeeks();
    void slotTestIndexFile();
    void slotTestVfr();
    void slotTestTenBit();
    void slotTestBrokenFiles();
    void slotTestProxy();
    void slotTestProxyRandomAccess();

private:
    QTemporaryDir m_dir;
    QString m_clip;
    bool ffmpeg(const QStringList &args);
    QByteArray ffmpegOutput(const QStringList &args);
};

#endif // TESTMEDIASOURCE_SV_H
