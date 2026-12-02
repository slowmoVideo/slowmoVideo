#ifndef TESTAVCONVINFO_SV_H
#define TESTAVCONVINFO_SV_H

#include <QObject>

/// Tests which ffmpeg program is chosen (settings, bundled, PATH).
class TestAvconvInfo_sV : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase();
    void cleanup();
    void testAutomatic();
    void testOldDefaultIsAutomatic();
    void testMissingConfiguredFallsBack();
    void testUserChoice();
    void testBundledBeforePath();
};

#endif // TESTAVCONVINFO_SV_H
