#include "testMediaSink_sV.h"

#include "../media/mediaError_sV.h"
#include "../media/mediaInfo_sV.h"
#include "../media/mediaRemux_sV.h"
#include "../media/mediaSink_sV.h"
#include "../media/mediaSource_sV.h"

#include <QFile>
#include <QPainter>
#include <functional>

namespace {

/// Returns the message of the MediaError_sV that f throws, or a null string
QString mediaError(const std::function<void()> &f)
{
    try {
        f();
    } catch (MediaError_sV &err) {
        return err.message();
    }
    return QString();
}

/// Test frame: gradient with a square that moves with n
QImage testFrame(QSize size, int n)
{
    QImage image(size, QImage::Format_RGB32);
    for (int y = 0; y < size.height(); y++) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < size.width(); x++) {
            line[x] = qRgb(255 * x / size.width(), 255 * y / size.height(), (x + y + 7 * n) % 256);
        }
    }
    QPainter p(&image);
    p.fillRect(QRect(10 + 4 * n, 20, 40, 40), Qt::white);
    return image;
}

/// Mean absolute difference per channel
double meanDiff(const QImage &a, const QImage &b)
{
    if (a.size() != b.size()) {
        return 1e9;
    }
    const QImage ca = a.convertToFormat(QImage::Format_RGB32);
    const QImage cb = b.convertToFormat(QImage::Format_RGB32);
    double sum = 0;
    for (int y = 0; y < ca.height(); y++) {
        const QRgb *la = reinterpret_cast<const QRgb *>(ca.constScanLine(y));
        const QRgb *lb = reinterpret_cast<const QRgb *>(cb.constScanLine(y));
        for (int x = 0; x < ca.width(); x++) {
            sum += qAbs(qRed(la[x]) - qRed(lb[x])) + qAbs(qGreen(la[x]) - qGreen(lb[x]))
                    + qAbs(qBlue(la[x]) - qBlue(lb[x]));
        }
    }
    return sum / (3.0 * ca.width() * ca.height());
}

void encode(const QString &file, MediaSink_sV::Preset preset, int frames, QSize size = QSize(320, 240),
            int num = 25, int den = 1, const QString &options = QString())
{
    MediaSink_sV sink(file, size, num, den, preset, options);
    for (int i = 0; i < frames; i++) {
        sink.write(testFrame(size, i));
    }
    sink.finish();
}

}

void TestMediaSink_sV::slotTestPresets()
{
    MediaSink_sV::EncoderSettings s = MediaSink_sV::settings(MediaSink_sV::H264);
    QCOMPARE(s.encoder, QString("libx264"));
    QCOMPARE(s.pixelFormat, QString("yuv420p"));
    QVERIFY(s.options.contains(qMakePair(QString("crf"), QString("18"))));

    s = MediaSink_sV::settings(MediaSink_sV::HEVC);
    QCOMPARE(s.encoder, QString("libx265"));
    QCOMPARE(s.pixelFormat, QString("yuv420p"));
    QVERIFY(s.options.contains(qMakePair(QString("crf"), QString("20"))));

    s = MediaSink_sV::settings(MediaSink_sV::ProRes);
    QCOMPARE(s.encoder, QString("prores_ks"));
    QCOMPARE(s.pixelFormat, QString("yuv422p10le"));
    QVERIFY(s.options.contains(qMakePair(QString("profile"), QString("hq"))));

    s = MediaSink_sV::settings(MediaSink_sV::FFV1);
    QCOMPARE(s.encoder, QString("ffv1"));

    QCOMPARE(MediaSink_sV::defaultExtension(MediaSink_sV::H264), QString("mp4"));
    QCOMPARE(MediaSink_sV::defaultExtension(MediaSink_sV::ProRes), QString("mov"));
    QCOMPARE(MediaSink_sV::defaultExtension(MediaSink_sV::FFV1), QString("mkv"));
}

void TestMediaSink_sV::slotTestPresetIds()
{
    bool ok;
    for (MediaSink_sV::Preset preset : MediaSink_sV::presets()) {
        QCOMPARE(MediaSink_sV::presetFromId(MediaSink_sV::presetId(preset), &ok), preset);
        QVERIFY(ok);
    }
    // Values older projects stored (ffmpeg encoder names, or empty for "from the extension")
    QCOMPARE(MediaSink_sV::presetFromId("", &ok), MediaSink_sV::H264);
    QVERIFY(ok);
    QCOMPARE(MediaSink_sV::presetFromId("libx264", &ok), MediaSink_sV::H264);
    QCOMPARE(MediaSink_sV::presetFromId("libx265", &ok), MediaSink_sV::HEVC);
    QCOMPARE(MediaSink_sV::presetFromId("prores_ks", &ok), MediaSink_sV::ProRes);
    QCOMPARE(MediaSink_sV::presetFromId("mpeg4", &ok), MediaSink_sV::H264);
    QVERIFY(!ok);
}

void TestMediaSink_sV::slotTestParseOptions()
{
    QVERIFY(MediaSink_sV::parseOptions("").isEmpty());
    QVERIFY(MediaSink_sV::parseOptions("  ").isEmpty());

    QList<QPair<QString, QString> > options = MediaSink_sV::parseOptions("crf=16:preset=slow");
    QCOMPARE(options.size(), 2);
    QCOMPARE(options.at(0), qMakePair(QString("crf"), QString("16")));
    QCOMPARE(options.at(1), qMakePair(QString("preset"), QString("slow")));

    // Values with : and = are quoted or escaped
    options = MediaSink_sV::parseOptions("x265-params='aq-mode=3:psy-rd=1':crf=19");
    QCOMPARE(options.size(), 2);
    QCOMPARE(options.at(0), qMakePair(QString("x265-params"), QString("aq-mode=3:psy-rd=1")));
    options = MediaSink_sV::parseOptions("x265-params=aq-mode\\=3\\:psy-rd\\=1");
    QCOMPARE(options.at(0).second, QString("aq-mode=3:psy-rd=1"));

    QVERIFY(!mediaError([] { MediaSink_sV::parseOptions("crf"); }).isNull());
    QVERIFY(!mediaError([] { MediaSink_sV::parseOptions("crf=16:preset"); }).isNull());
}

void TestMediaSink_sV::slotTestFitsContainer()
{
    QVERIFY(MediaSink_sV::fitsContainer(MediaSink_sV::H264, "a.mp4"));
    QVERIFY(MediaSink_sV::fitsContainer(MediaSink_sV::H264, "a.mkv"));
    QVERIFY(MediaSink_sV::fitsContainer(MediaSink_sV::HEVC, "a.mp4"));
    QVERIFY(MediaSink_sV::fitsContainer(MediaSink_sV::ProRes, "a.mov"));
    QVERIFY(MediaSink_sV::fitsContainer(MediaSink_sV::FFV1, "a.mkv"));
    QVERIFY(!MediaSink_sV::fitsContainer(MediaSink_sV::ProRes, "a.mp4"));
    QVERIFY(!MediaSink_sV::fitsContainer(MediaSink_sV::H264, "a.unknownextension"));
    QVERIFY(!MediaSink_sV::fitsContainer(MediaSink_sV::H264, "noextension"));
}

void TestMediaSink_sV::slotTestRoundTrip_data()
{
    QTest::addColumn<int>("preset");
    QTest::addColumn<QString>("codec");
    QTest::addColumn<QString>("pixelFormat");
    QTest::addColumn<double>("maxDiff");
    QTest::newRow("h264") << int(MediaSink_sV::H264) << "h264" << "yuv420p" << 3.0;
    QTest::newRow("hevc") << int(MediaSink_sV::HEVC) << "hevc" << "yuv420p" << 3.0;
    QTest::newRow("prores") << int(MediaSink_sV::ProRes) << "prores" << "yuv422p10le" << 2.0;
    QTest::newRow("ffv1") << int(MediaSink_sV::FFV1) << "ffv1" << "bgr0" << 0.0;
}

void TestMediaSink_sV::slotTestRoundTrip()
{
    QFETCH(int, preset);
    QFETCH(QString, codec);
    QFETCH(QString, pixelFormat);
    QFETCH(double, maxDiff);
    const MediaSink_sV::Preset p = MediaSink_sV::Preset(preset);
    const QString file = m_dir.filePath("roundtrip." + MediaSink_sV::defaultExtension(p));
    const QSize size(320, 240);
    const int frames = 12;
    encode(file, p, frames, size);

    const MediaInfo_sV info = MediaInfo_sV::probe(file);
    QCOMPARE(info.codec, codec);
    QCOMPARE(info.pixelFormat, pixelFormat);
    QCOMPARE(info.width, size.width());
    QCOMPARE(info.height, size.height());
    QCOMPARE(info.rateNum, 25);
    QCOMPARE(info.rateDen, 1);

    auto index = std::make_shared<const FrameIndex_sV>(FrameIndex_sV::scan(file));
    QCOMPARE(index->size(), int64_t(frames));
    MediaSource_sV source(file, index);
    for (int i : {0, 5, 11}) {
        const double diff = meanDiff(source.image(i), testFrame(size, i));
        QVERIFY2(diff <= maxDiff, qPrintable(QString("frame %1: mean difference %2").arg(i).arg(diff)));
    }
}

void TestMediaSink_sV::slotTestRationalRate()
{
    const QString file = m_dir.filePath("ntsc.mp4");
    encode(file, MediaSink_sV::H264, 30, QSize(160, 120), 30000, 1001);
    const MediaInfo_sV info = MediaInfo_sV::probe(file);
    QCOMPARE(info.rateNum, 30000);
    QCOMPARE(info.rateDen, 1001);
    QCOMPARE(FrameIndex_sV::scan(file).size(), int64_t(30));
    // 30 frames at 29.97 fps
    QVERIFY(qAbs(info.duration - 30 * 1001 / 30000.0) < 0.01);
}

void TestMediaSink_sV::slotTestOddSize()
{
    const QString file = m_dir.filePath("odd.mp4");
    MediaSink_sV sink(file, QSize(321, 241), 25, 1, MediaSink_sV::H264);
    QVERIFY(sink.size() == QSize(320, 240));
    sink.write(testFrame(QSize(321, 241), 0));
    sink.finish();
    QCOMPARE(MediaInfo_sV::probe(file).width, 320);

    // 4:4:4 RGB keeps odd sizes
    MediaSink_sV ffv1(m_dir.filePath("odd.mkv"), QSize(321, 241), 25, 1, MediaSink_sV::FFV1);
    QVERIFY(ffv1.size() == QSize(321, 241));
}

void TestMediaSink_sV::slotTestOptionsApplied()
{
    // A lower CRF gives a larger file
    const QString high = m_dir.filePath("crf10.mp4");
    const QString low = m_dir.filePath("crf40.mp4");
    encode(high, MediaSink_sV::H264, 10, QSize(320, 240), 25, 1, "crf=10");
    encode(low, MediaSink_sV::H264, 10, QSize(320, 240), 25, 1, "crf=40:preset=ultrafast");
    QVERIFY(QFileInfo(high).size() > 2 * QFileInfo(low).size());
}

void TestMediaSink_sV::slotTestErrors()
{
    // Output folder not writable
    QDir(m_dir.path()).mkdir("readonly");
    const QString readonly = m_dir.filePath("readonly");
    QFile::setPermissions(readonly, QFile::ReadOwner | QFile::ExeOwner);
    const QString unwritable = readonly + "/out.mp4";
    QString message = mediaError([&] { MediaSink_sV(unwritable, QSize(64, 64), 25, 1, MediaSink_sV::H264); });
    QFile::setPermissions(readonly, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    QVERIFY2(message.contains(unwritable), qPrintable(message));
    QVERIFY2(message.contains("Permission denied"), qPrintable(message));

    // Unknown option
    const QString file = m_dir.filePath("err.mp4");
    message = mediaError([&] { MediaSink_sV(file, QSize(64, 64), 25, 1, MediaSink_sV::H264, "nosuchoption=1"); });
    QVERIFY2(message.contains("nosuchoption") && message.contains(file), qPrintable(message));

    // Invalid value
    message = mediaError([&] { MediaSink_sV(file, QSize(64, 64), 25, 1, MediaSink_sV::H264, "preset=nosuchpreset"); });
    QVERIFY2(message.contains(file), qPrintable(message));

    // Invalid syntax
    QVERIFY(!mediaError([&] { MediaSink_sV(file, QSize(64, 64), 25, 1, MediaSink_sV::H264, "crf"); }).isNull());

    // Unknown extension, and a container that cannot hold the codec
    message = mediaError([&] { MediaSink_sV(m_dir.filePath("x.unknownextension"), QSize(64, 64), 25, 1,
                                            MediaSink_sV::H264); });
    QVERIFY2(!message.isNull(), "unknown extension");
    message = mediaError([&] { MediaSink_sV(m_dir.filePath("x.mp4"), QSize(64, 64), 25, 1, MediaSink_sV::ProRes); });
    QVERIFY2(message.contains(".mov"), qPrintable(message));

    // Invalid frame rate
    QVERIFY(!mediaError([&] { MediaSink_sV(file, QSize(64, 64), 0, 1, MediaSink_sV::H264); }).isNull());
}

void TestMediaSink_sV::slotTestResumeJoin_data()
{
    QTest::addColumn<int>("preset");
    QTest::addColumn<double>("maxDiff");
    QTest::newRow("H.264 MP4") << int(MediaSink_sV::H264) << 4.0;
    QTest::newRow("ProRes MOV") << int(MediaSink_sV::ProRes) << 2.0;
    QTest::newRow("FFV1 MKV") << int(MediaSink_sV::FFV1) << 0.0;
}

void TestMediaSink_sV::slotTestResumeJoin()
{
    // A render cut off by a crash, continued in a second part and joined (spec 003 B15)
    QFETCH(int, preset);
    QFETCH(double, maxDiff);
    const MediaSink_sV::Preset p = MediaSink_sV::Preset(preset);
    const QString ext = MediaSink_sV::defaultExtension(p);
    const QSize size(160, 120);
    const int total = 120;
    auto write = [&](const QString &file, int from, int to) {
        MediaSink_sV sink(file, size, 25, 1, p, QString(), true);
        for (int i = from; i < to; i++) {
            sink.write(testFrame(size, i));
        }
        sink.finish();
    };

    // A finished resumable file: every frame is kept
    const QString whole = m_dir.filePath("whole." + ext);
    write(whole, 0, 30);
    QCOMPARE(MediaRemux_sV::completeFrames(whole), int64_t(30));

    // Cut off in the middle of the last part of the file
    const QString first = m_dir.filePath("first." + ext);
    write(first, 0, total);
    QFile f(first);
    QVERIFY(f.open(QIODevice::ReadWrite));
    QVERIFY(f.resize(f.size() * 8 / 10));
    f.close();
    const int64_t kept = MediaRemux_sV::completeFrames(first);
    QVERIFY2(kept > 0 && kept < total, qPrintable(QString("%1 frames kept").arg(kept)));
    // H.264: whole groups of pictures (a keyframe at least every 2 s, more at scene cuts); the frames
    // around the join below decode correctly only if the cut is at a keyframe

    // The rest, joined
    const QString second = m_dir.filePath("second." + ext);
    write(second, int(kept), total);
    QVERIFY(MediaRemux_sV::canJoin(first, second));
    const QString joined = m_dir.filePath("joined." + ext);
    MediaRemux_sV::join(first, kept, second, joined);
    QCOMPARE(MediaRemux_sV::packetCount(joined), int64_t(total));
    QVERIFY(MediaRemux_sV::completeFrames(joined) >= kept);
    const MediaInfo_sV info = MediaInfo_sV::probe(joined);
    QVERIFY2(qAbs(info.duration - total / 25.0) < 0.05, qPrintable(QString::number(info.duration)));
    auto index = std::make_shared<const FrameIndex_sV>(FrameIndex_sV::scan(joined));
    QCOMPARE(index->size(), int64_t(total));
    MediaSource_sV source(joined, index);
    for (int i : { 0, int(kept) - 1, int(kept), int(kept) + 1, total - 1 }) {
        const double diff = meanDiff(source.image(i), testFrame(size, i));
        QVERIFY2(diff <= maxDiff, qPrintable(QString("frame %1: mean difference %2").arg(i).arg(diff)));
    }

    // Remuxing a finished file keeps all frames
    const QString remuxed = m_dir.filePath("remuxed." + ext);
    MediaRemux_sV::remux(whole, remuxed);
    QCOMPARE(MediaRemux_sV::packetCount(remuxed), int64_t(30));

    // Parts that do not fit together are not joined
    const QString other = m_dir.filePath("other." + ext);
    {
        MediaSink_sV sink(other, QSize(320, 240), 25, 1, p, QString(), true);
        sink.write(testFrame(QSize(320, 240), 0));
        sink.finish();
    }
    QString why;
    QVERIFY(!MediaRemux_sV::canJoin(first, other, &why));
    QVERIFY(why.contains("size"));
    QVERIFY(!mediaError([&]() { MediaRemux_sV::join(first, kept, other, m_dir.filePath("bad." + ext)); }).isEmpty());
}
