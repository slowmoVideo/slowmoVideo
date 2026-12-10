#include "testMediaSource_sV.h"

#include "../media/mediaInfo_sV.h"
#include "../media/mediaSource_sV.h"
#include "../media/mediaError_sV.h"
#include "../media/proxy_sV.h"

#include <QElapsedTimer>
#include <QProcess>
#include <QRandomGenerator>
#include <functional>

namespace {
/// QVERIFY_THROWS_EXCEPTION does not work with Error_sV (what() returns a QString)
bool throwsMediaError(const std::function<void()> &f)
{
    try {
        f();
    } catch (MediaError_sV &) {
        return true;
    }
    return false;
}
}
#include <algorithm>
#include <numeric>
#include <random>

bool TestMediaSource_sV::ffmpeg(const QStringList &args)
{
    QProcess p;
    p.start("ffmpeg", QStringList() << "-hide_banner" << "-loglevel" << "error" << "-y" << args);
    p.waitForFinished(120000);
    if (p.exitCode() != 0) {
        qWarning() << "ffmpeg" << args << p.readAllStandardError();
    }
    return p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
}

QByteArray TestMediaSource_sV::ffmpegOutput(const QStringList &args)
{
    QProcess p;
    p.start("ffmpeg", QStringList() << "-hide_banner" << "-loglevel" << "error" << args);
    p.waitForFinished(120000);
    return p.readAllStandardOutput();
}

void TestMediaSource_sV::initTestCase()
{
    QVERIFY(m_dir.isValid());
    // 50 frames, 25 fps, H.264 with B-frames and a keyframe every 10 frames
    m_clip = m_dir.filePath("clip.mp4");
    QVERIFY(ffmpeg({"-f", "lavfi", "-i", "testsrc2=size=320x240:rate=25", "-frames:v", "50",
                    "-c:v", "libx264", "-g", "10", "-bf", "2", "-pix_fmt", "yuv420p", m_clip}));
}

void TestMediaSource_sV::slotTestInfo()
{
    const MediaInfo_sV info = MediaInfo_sV::probe(m_clip);
    QCOMPARE(info.width, 320);
    QCOMPARE(info.height, 240);
    QCOMPARE(info.rateNum, 25);
    QCOMPARE(info.rateDen, 1);
    QCOMPARE(info.frameCount, int64_t(50));
    QCOMPARE(info.bitDepth, 8);
    QCOMPARE(info.codec, QString("h264"));
    QCOMPARE(info.pixelFormat, QString("yuv420p"));
    QCOMPARE(info.rotation, 0);
    QVERIFY(qAbs(info.duration - 2.0) < 0.05);

    const FrameIndex_sV index = FrameIndex_sV::scan(m_clip);
    QCOMPARE(index.size(), int64_t(50));
    QVERIFY(!index.isVfr());
    QVERIFY(std::is_sorted(index.pts.begin(), index.pts.end()));
    QCOMPARE(int(std::count(index.keyframe.begin(), index.keyframe.end(), 1)), 5);
    QCOMPARE(index.keyframeBefore(15), int64_t(10));
    QCOMPARE(index.keyframeBefore(9), int64_t(0));
}

void TestMediaSource_sV::slotTestRotation()
{
    const QString rotated = m_dir.filePath("rotated.mp4");
    QVERIFY(ffmpeg({"-display_rotation", "90", "-i", m_clip, "-c", "copy", rotated}));
    const MediaInfo_sV info = MediaInfo_sV::probe(rotated);
    // display_rotation is counter-clockwise; MediaInfo is clockwise
    QCOMPARE(info.rotation, 270);
    QCOMPARE(info.displayWidth(), 240);
    QCOMPARE(info.displayHeight(), 320);
    MediaSource_sV source(rotated, std::make_shared<FrameIndex_sV>(FrameIndex_sV::scan(rotated)));
    const cv::Mat frame = source.frame(3);
    QCOMPARE(frame.cols, 240);
    QCOMPARE(frame.rows, 320);
    QVERIFY(source.image(3).size() == QSize(240, 320));
}

void TestMediaSource_sV::slotTestFramesMatchFfmpeg()
{
    // All frames as decoded by the ffmpeg program, 16 bit and 8 bit
    const QByteArray raw16 = ffmpegOutput({"-i", m_clip, "-f", "rawvideo", "-pix_fmt", "bgr48le", "-"});
    const QByteArray raw8 = ffmpegOutput({"-i", m_clip, "-f", "rawvideo", "-pix_fmt", "bgra", "-"});
    const int size16 = 320 * 240 * 6;
    const int size8 = 320 * 240 * 4;
    QCOMPARE(raw16.size(), 50 * size16);
    QCOMPARE(raw8.size(), 50 * size8);

    MediaSource_sV source(m_clip, std::make_shared<FrameIndex_sV>(FrameIndex_sV::scan(m_clip)));
    for (int i : {0, 1, 9, 10, 23, 49}) {
        const cv::Mat frame = source.frame(i);
        QCOMPARE(frame.type(), CV_16UC3);
        const cv::Mat expected(240, 320, CV_16UC3, const_cast<char *>(raw16.constData()) + i * size16);
        cv::Mat diff;
        cv::absdiff(frame, expected, diff);
        double maxDiff = 0;
        cv::minMaxLoc(diff.reshape(1), nullptr, &maxDiff);
        QVERIFY2(maxDiff == 0, qPrintable(QString("frame %1: 16-bit difference up to %2").arg(i).arg(maxDiff)));

        const QImage image = source.image(i);
        const QImage image16 = toQImage(frame);
        int diff8 = 0, diff16to8 = 0;
        const uchar *expected8 = reinterpret_cast<const uchar *>(raw8.constData()) + i * size8;
        for (int y = 0; y < 240; y++) {
            const uchar *a = image.constScanLine(y);
            const uchar *b = image16.constScanLine(y);
            const uchar *e = expected8 + y * 320 * 4;
            for (int x = 0; x < 320 * 4; x++) {
                if (x % 4 == 3) {
                    continue;
                }
                diff8 = qMax(diff8, qAbs(a[x] - e[x]));
                diff16to8 = qMax(diff16to8, qAbs(b[x] - e[x]));
            }
        }
        QVERIFY2(diff8 == 0, qPrintable(QString("frame %1: 8-bit difference up to %2").arg(i).arg(diff8)));
        // 16 bit → 8 bit (v/257) is not the same as converting YUV to 8 bit directly
        QVERIFY2(diff16to8 <= 4, qPrintable(QString("frame %1: 16→8 bit difference up to %2").arg(i).arg(diff16to8)));
    }
}

void TestMediaSource_sV::slotTestSeeks()
{
    auto index = std::make_shared<FrameIndex_sV>(FrameIndex_sV::scan(m_clip));
    std::vector<cv::Mat> sequential;
    {
        MediaSource_sV source(m_clip, index);
        for (int i = 0; i < 50; i++) {
            sequential.push_back(source.frame(i));
        }
        QCOMPARE(source.seekCount(), 1); // only the first request
    }
    {
        // Forward with gaps: decoding continues within a GOP, seeks across keyframes
        MediaSource_sV source(m_clip, index);
        source.frame(0);
        source.frame(3);
        source.frame(8);
        QCOMPARE(source.seekCount(), 1);
        source.frame(25); // keyframe 20 lies between: seek
        QCOMPARE(source.seekCount(), 2);
    }
    {
        // Random order, backwards included: same frames
        MediaSource_sV source(m_clip, index);
        std::vector<int> order(50);
        std::iota(order.begin(), order.end(), 0);
        std::mt19937 rng(42);
        std::shuffle(order.begin(), order.end(), rng);
        for (int i : order) {
            const cv::Mat frame = source.frame(i);
            QVERIFY2(cv::norm(frame, sequential[i], cv::NORM_INF) == 0, qPrintable(QString("frame %1").arg(i)));
        }
        source.frame(49);
        source.frame(0);
        QVERIFY(cv::norm(source.frame(0), sequential[0], cv::NORM_INF) == 0);
    }
    MediaSource_sV source(m_clip, index);
    QVERIFY(throwsMediaError([&] { source.frame(50); }));
}

void TestMediaSource_sV::slotTestIndexFile()
{
    const FrameIndex_sV index = FrameIndex_sV::scan(m_clip);
    const QString file = m_dir.filePath("index.bin");
    QVERIFY(index.save(file));
    FrameIndex_sV loaded;
    QVERIFY(loaded.load(file));
    QVERIFY(loaded.pts == index.pts);
    QVERIFY(loaded.keyframe == index.keyframe);
    QCOMPARE(loaded.timeBaseNum, index.timeBaseNum);
    QCOMPARE(loaded.timeBaseDen, index.timeBaseDen);

    // A damaged file is rejected
    QFile f(file);
    QVERIFY(f.open(QIODevice::ReadWrite));
    f.resize(f.size() / 2);
    f.close();
    FrameIndex_sV damaged;
    QVERIFY(!damaged.load(file));
    QVERIFY(!damaged.load(m_dir.filePath("missing.bin")));
}

void TestMediaSource_sV::slotTestVfr()
{
    // Every third frame is 10 ms late
    const QString vfr = m_dir.filePath("vfr.mkv");
    QVERIFY(ffmpeg({"-f", "lavfi", "-i", "testsrc2=size=320x240:rate=25", "-frames:v", "40",
                    "-vf", "settb=1/1000,setpts='(N*0.04+if(eq(mod(N,3),1),0.01,0))/TB'", "-fps_mode", "passthrough",
                    "-enc_time_base:v", "1/1000", "-c:v", "libx264", "-pix_fmt", "yuv420p", vfr}));
    const FrameIndex_sV index = FrameIndex_sV::scan(vfr);
    QCOMPARE(index.size(), int64_t(40));
    QVERIFY(index.isVfr());
    MediaSource_sV source(vfr, std::make_shared<FrameIndex_sV>(index));
    QCOMPARE(source.frame(39).cols, 320);
}

void TestMediaSource_sV::slotTestTenBit()
{
    const QString clip = m_dir.filePath("10bit.mkv");
    QVERIFY(ffmpeg({"-f", "lavfi", "-i", "testsrc2=size=320x240:rate=30", "-frames:v", "10",
                    "-c:v", "libx265", "-x265-params", "log-level=error", "-pix_fmt", "yuv420p10le", clip}));
    const MediaInfo_sV info = MediaInfo_sV::probe(clip);
    QCOMPARE(info.bitDepth, 10);
    QCOMPARE(info.codec, QString("hevc"));
    MediaSource_sV source(clip, std::make_shared<FrameIndex_sV>(FrameIndex_sV::scan(clip)));
    const cv::Mat frame = source.frame(5);
    // 16-bit values, not 8-bit values scaled by 257
    cv::Mat remainder;
    int notScaled8 = 0;
    for (int y = 0; y < frame.rows; y++) {
        const ushort *row = frame.ptr<ushort>(y);
        for (int x = 0; x < frame.cols * 3; x++) {
            notScaled8 += (row[x] % 257) != 0;
        }
    }
    QVERIFY(notScaled8 > 0);
    QVERIFY(source.image(5).size() == QSize(320, 240));
}

void TestMediaSource_sV::slotTestBrokenFiles()
{
    const QString text = m_dir.filePath("notes.txt");
    {
        QFile f(text);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("not a video\n");
    }
    try {
        MediaInfo_sV::probe(text);
        QFAIL("A text file is not a video");
    } catch (MediaError_sV &err) {
        QVERIFY2(err.message().contains("notes.txt"), qPrintable(err.message()));
    }
    QVERIFY(throwsMediaError([&] { MediaInfo_sV::probe(m_dir.filePath("missing.mp4")); }));

    // Truncated: the second half is missing
    const QString truncated = m_dir.filePath("truncated.mkv");
    QVERIFY(ffmpeg({"-i", m_clip, "-c", "copy", truncated}));
    QFile f(truncated);
    QVERIFY(f.open(QIODevice::ReadWrite));
    f.resize(f.size() / 2);
    f.close();
    try {
        const FrameIndex_sV index = FrameIndex_sV::scan(truncated);
        QVERIFY(index.size() < 50);
        MediaSource_sV source(truncated, std::make_shared<FrameIndex_sV>(index));
        for (int64_t i = 0; i < index.size(); i++) {
            try {
                source.frame(i);
            } catch (MediaError_sV &) {
                // the last frames may not be decodable; an error, no crash
            }
        }
    } catch (MediaError_sV &err) {
        qDebug() << "Truncated file:" << err.message();
    }
}

void TestMediaSource_sV::slotTestProxy()
{
    const QString dir = m_dir.filePath("proxy");
    auto index = std::make_shared<FrameIndex_sV>(FrameIndex_sV::scan(m_clip));
    {
        ProxyBuilder_sV builder(dir, m_clip, index);
        builder.start();
        QVERIFY(builder.wait(60000));
        QVERIFY2(builder.error().isEmpty(), qPrintable(builder.error()));
        QCOMPARE(builder.done(), int64_t(50));
    }
    QVERIFY(Proxy_sV::complete(dir));
    QCOMPARE(QDir(dir).entryList(QStringList() << "*.part").size(), 0);
    ProxyReader_sV reader(dir);
    QVERIFY(reader.available(49));
    MediaSource_sV source(m_clip, index);
    for (int i : {0, 17, 49}) {
        const QImage proxy = reader.image(i);
        QVERIFY(proxy.size() == QSize(320, 240)); // not larger than the source
        // Similar to the source frame (lossy)
        const QImage original = source.image(i);
        double sum = 0;
        for (int y = 0; y < 240; y++) {
            for (int x = 0; x < 320; x++) {
                sum += qAbs(qGray(proxy.pixel(x, y)) - qGray(original.pixel(x, y)));
            }
        }
        QVERIFY2(sum / (320 * 240) < 4, qPrintable(QString("frame %1: mean difference %2").arg(i).arg(sum / (320 * 240))));
    }
    // Different frames differ
    QVERIFY(reader.image(0) != reader.image(17));

    // Proxy size for large sources
    QVERIFY(Proxy_sV::sizeFor(QSize(1920, 1080)) == QSize(480, 270));
    QVERIFY(Proxy_sV::sizeFor(QSize(1080, 1920)) == QSize(480, 854));
}

void TestMediaSource_sV::slotTestProxyRandomAccess()
{
    // Spec 007, H2: any frame of a complete proxy in at most 10 ms (median) / 20 ms (95th percentile),
    // across segments, without opening a segment again while it is among the last four
    const QString clip = m_dir.filePath("long.mp4");
    const int frames = 3 * Proxy_sV::segmentLength() + 40; // 4 segments
    QVERIFY(ffmpeg({"-f", "lavfi", "-i", "testsrc2=size=960x540:rate=25", "-frames:v", QString::number(frames),
                    "-c:v", "libx264", "-preset", "ultrafast", "-pix_fmt", "yuv420p", clip}));
    const QString dir = m_dir.filePath("proxy-random");
    auto index = std::make_shared<FrameIndex_sV>(FrameIndex_sV::scan(clip));
    {
        ProxyBuilder_sV builder(dir, clip, index);
        builder.start();
        QVERIFY(builder.wait(120000));
        QVERIFY2(builder.error().isEmpty(), qPrintable(builder.error()));
    }
    QVERIFY(Proxy_sV::complete(dir));

    // The index is saved with each segment and matches a scan
    FrameIndex_sV saved;
    QVERIFY(saved.load(Proxy_sV::indexPath(dir, 1)));
    // All-intra: every frame is a keyframe
    const FrameIndex_sV segment = FrameIndex_sV::scan(Proxy_sV::segmentPath(dir, 1));
    QVERIFY(saved.pts == segment.pts);
    QCOMPARE(segment.size(), int64_t(Proxy_sV::segmentLength()));
    for (uint8_t key : segment.keyframe) {
        QCOMPARE(int(key), 1);
    }

    ProxyReader_sV reader(dir);
    QRandomGenerator random(7);
    std::vector<double> ms;
    QElapsedTimer timer;
    QImage previous;
    for (int i = 0; i < 200; i++) {
        const int frame = random.bounded(frames);
        timer.start();
        QVERIFY(reader.available(frame));
        const QImage image = reader.image(frame);
        ms.push_back(timer.nsecsElapsed() / 1e6);
        QVERIFY(image.size() == QSize(480, 270));
    }
    QCOMPARE(reader.opens(), 4); // each segment once
    std::sort(ms.begin(), ms.end());
    const double median = ms[ms.size() / 2];
    const double p95 = ms[ms.size() * 95 / 100];
    qInfo().noquote() << QString("Proxy random access: median %1 ms, 95th percentile %2 ms, max %3 ms")
                         .arg(median, 0, 'f', 2).arg(p95, 0, 'f', 2).arg(ms.back(), 0, 'f', 2);
    QVERIFY2(median <= 10, qPrintable(QString("median %1 ms").arg(median)));
    QVERIFY2(p95 <= 20, qPrintable(QString("95th percentile %1 ms").arg(p95)));

    // The same frame as decoding the segment in order
    MediaSource_sV inOrder(Proxy_sV::segmentPath(dir, 2),
                           std::make_shared<FrameIndex_sV>(FrameIndex_sV::scan(Proxy_sV::segmentPath(dir, 2))));
    QVERIFY(reader.image(2 * Proxy_sV::segmentLength() + 100) == inOrder.image(100));
}
