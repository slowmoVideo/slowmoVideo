#ifndef TESTBITDEPTH_SV_H
#define TESTBITDEPTH_SV_H

#include <QObject>
#include <QTemporaryDir>
#include <QtTest/QtTest>

/// 16 bit from source to output (spec 006, batch 6c)
class TestBitDepth_sV : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase();
    void slotTestConversions();
    void slotTestDecode_data();
    void slotTestDecode();
    void slotTestEncode_data();
    void slotTestEncode();
    void slotTestEightBitSinkUnchanged();
    void slotTestImages();
    void slotTestImagesSource();
    void slotTestProjectSetting();

private:
    QTemporaryDir m_dir;
};

#endif // TESTBITDEPTH_SV_H
