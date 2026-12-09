#include "testPreviewLoader_sV.h"

#include "../project/previewLoader_sV.h"

#include <QSignalSpy>
#include <QThread>
#include <atomic>

namespace {
/// A frame whose first pixel tells its number
QImage frameImage(int frame)
{
    QImage image(4, 4, QImage::Format_RGB32);
    image.fill(QColor::fromRgb(frame % 256, frame / 256, 0));
    return image;
}
int frameOf(const QImage &image)
{
    const QRgb p = image.pixel(0, 0);
    return qRed(p) + 256 * qGreen(p);
}
}

void TestPreviewLoader_sV::slotTestLatestWins()
{
    // Spec 007, H2: of 100 requests in a row, at most the running one and the last one are loaded
    std::atomic<int> loads(0);
    PreviewLoader_sV loader([&loads](int frame) {
        loads++;
        QThread::msleep(20);
        return frameImage(frame);
    });
    QSignalSpy ready(&loader, &PreviewLoader_sV::frameReady);
    for (int i = 0; i < 100; i++) {
        loader.request(PreviewLoader_sV::CurveMonitor, i);
    }
    QTRY_VERIFY_WITH_TIMEOUT(loader.idle() && ready.size() > 0, 5000);
    QTest::qWait(50); // nothing else arrives
    QVERIFY2(loader.loadCount() <= 2, qPrintable(QString("%1 loads").arg(loader.loadCount())));
    QVERIFY(loads <= 2);
    // Only the last request is shown; the out-of-date one is dropped
    QCOMPARE(ready.size(), 1);
    QCOMPARE(ready.at(0).at(0).toInt(), int(PreviewLoader_sV::CurveMonitor));
    QCOMPARE(ready.at(0).at(1).toInt(), 99);
    QCOMPARE(frameOf(ready.at(0).at(2).value<QImage>()), 99);
}

void TestPreviewLoader_sV::slotTestChannels()
{
    // A request of one monitor does not replace the request of the other one
    PreviewLoader_sV loader([](int frame) {
        QThread::msleep(5);
        return frameImage(frame);
    });
    QSignalSpy ready(&loader, &PreviewLoader_sV::frameReady);
    loader.request(PreviewLoader_sV::InputMonitor, 10);
    loader.request(PreviewLoader_sV::CurveMonitor, 20);
    QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 2, 5000);
    QSet<int> frames;
    for (const QList<QVariant> &args : ready) {
        frames << args.at(1).toInt();
        QCOMPARE(args.at(0).toInt(), args.at(1).toInt() == 10 ? int(PreviewLoader_sV::InputMonitor)
                                                              : int(PreviewLoader_sV::CurveMonitor));
    }
    QCOMPARE(frames, QSet<int>({10, 20}));
}

void TestPreviewLoader_sV::slotTestMemory()
{
    // A frame loaded before is shown at once, without loading it again
    PreviewLoader_sV loader([](int frame) { return frameImage(frame); });
    QSignalSpy ready(&loader, &PreviewLoader_sV::frameReady);
    loader.request(PreviewLoader_sV::InputMonitor, 5);
    QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 1, 5000);
    const int loads = loader.loadCount();
    loader.request(PreviewLoader_sV::CurveMonitor, 5);
    QCOMPARE(ready.size(), 2); // synchronously
    QCOMPARE(loader.loadCount(), loads);

    // Prefetched frames, too
    loader.prefetch({30, 31});
    QTRY_VERIFY_WITH_TIMEOUT(loader.idle(), 5000);
    QTest::qWait(20);
    loader.request(PreviewLoader_sV::CurveMonitor, 31);
    QCOMPARE(ready.size(), 3);
    QCOMPARE(ready.last().at(1).toInt(), 31);
}

void TestPreviewLoader_sV::slotTestNotReady()
{
    std::atomic<bool> available(false);
    PreviewLoader_sV loader([](int frame) { return frameImage(frame); },
                            [&available](int) { return available.load(); });
    QSignalSpy ready(&loader, &PreviewLoader_sV::frameReady);
    QSignalSpy notReady(&loader, &PreviewLoader_sV::frameNotReady);
    loader.request(PreviewLoader_sV::InputMonitor, 300);
    QTRY_COMPARE_WITH_TIMEOUT(notReady.size(), 1, 5000);
    QCOMPARE(notReady.at(0).at(1).toInt(), 300);
    QCOMPARE(ready.size(), 0);

    // Not cached: when it becomes ready, a retry loads it
    available = true;
    loader.retryNotReady();
    QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 1, 5000);
    QCOMPARE(ready.at(0).at(1).toInt(), 300);
    // Nothing left to retry
    loader.retryNotReady();
    QTest::qWait(20);
    QCOMPARE(ready.size(), 1);
}

void TestPreviewLoader_sV::slotTestCancel()
{
    PreviewLoader_sV loader([](int frame) {
        QThread::msleep(20);
        return frameImage(frame);
    });
    QSignalSpy ready(&loader, &PreviewLoader_sV::frameReady);
    loader.request(PreviewLoader_sV::CurveMonitor, 1);
    loader.cancel(PreviewLoader_sV::CurveMonitor);
    QTRY_VERIFY_WITH_TIMEOUT(loader.idle(), 5000);
    QTest::qWait(50);
    QCOMPARE(ready.size(), 0);
}
