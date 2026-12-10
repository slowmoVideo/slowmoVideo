#include "testBitDepth_sV.h"
#include "../media/mediaInfo_sV.h"
#include "../media/mediaSink_sV.h"
#include "../media/mediaSource_sV.h"
#include "../project/imagesRenderTarget_sV.h"
#include "../project/imagesFrameSource_sV.h"
#include "../project/interpolator_sV.h"
#include "../project/project_sV.h"
#include "../project/projectPreferences_sV.h"
#include "../project/xmlProjectRW_sV.h"

#include <QProcess>

#include <opencv2/imgcodecs.hpp>

#include <set>

namespace {

const int W = 1024;
const int H = 64;

bool ffmpeg(const QStringList &args)
{
    QProcess p;
    p.start("ffmpeg", QStringList() << "-hide_banner" << "-loglevel" << "error" << "-y" << args);
    return p.waitForFinished(120000) && p.exitCode() == 0;
}

/// Grey ramp from black to white over the width, 16 bit
cv::Mat ramp16()
{
    cv::Mat ramp(H, W, CV_16UC3);
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            const ushort v = ushort(std::lround(65535.0 * x / (W - 1)));
            ramp.at<cv::Vec3w>(y, x) = cv::Vec3w(v, v, v);
        }
    }
    return ramp;
}

/// Distinct values of the green channel in the middle row
int levels(const cv::Mat &bgr16)
{
    std::set<ushort> values;
    for (int x = 0; x < bgr16.cols; x++) {
        values.insert(bgr16.at<cv::Vec3w>(bgr16.rows / 2, x)[1]);
    }
    return int(values.size());
}

/// Largest difference to the ramp in the middle row (16-bit units)
int rampError(const cv::Mat &bgr16)
{
    const cv::Mat ramp = ramp16();
    const int y = bgr16.rows / 2;
    return int(cv::norm(bgr16.row(y), ramp.row(y), cv::NORM_INF));
}

cv::Mat decode(const QString &file, int64_t frame = 0)
{
    MediaSource_sV source(file, std::make_shared<FrameIndex_sV>(FrameIndex_sV::scan(file)));
    return source.frame(frame);
}

}

void TestBitDepth_sV::initTestCase()
{
    QVERIFY(m_dir.isValid());
    // The ramp as a lossless 16-bit grey image, source for the clips
    QVERIFY(cv::imwrite(m_dir.filePath("ramp16.png").toStdString(), ramp16()));
}

void TestBitDepth_sV::slotTestConversions()
{
    // Every 16-bit value survives 16 bit → float → 16 bit
    cv::Mat all(256, 256, CV_16UC3);
    for (int i = 0; i < 65536; i++) {
        all.at<cv::Vec3w>(i / 256, i % 256) = cv::Vec3w(ushort(i), ushort(65535 - i), ushort(i));
    }
    const cv::Mat f = Interpolator_sV::toFloat(all);
    QCOMPARE(f.type(), CV_32FC3);
    QCOMPARE(cv::norm(Interpolator_sV::to16(f), all, cv::NORM_INF), 0.0);
    // Out of range values saturate
    const cv::Mat over(1, 2, CV_32FC3, cv::Scalar(1.2, -0.1, .5));
    const cv::Mat clipped = Interpolator_sV::to16(over);
    QCOMPARE(int(clipped.at<cv::Vec3w>(0, 0)[0]), 65535);
    QCOMPARE(int(clipped.at<cv::Vec3w>(0, 0)[1]), 0);
    QCOMPARE(int(clipped.at<cv::Vec3w>(0, 0)[2]), 32768);

    // Every 8-bit value survives 8 bit → 16 bit (×257) → 8 bit, and is v × 257 in between
    QImage image(256, 1, QImage::Format_RGB32);
    for (int x = 0; x < 256; x++) {
        image.setPixel(x, 0, qRgb(x, 255 - x, x / 2));
    }
    const cv::Mat m16 = toMat16(image);
    QCOMPARE(int(m16.at<cv::Vec3w>(0, 200)[2]), 200 * 257); // BGR: red is the third
    QVERIFY(toQImage(m16) == image);
    // 16 → 8 bit rounds to the nearest 8-bit value
    cv::Mat near(1, 2, CV_16UC3);
    near.at<cv::Vec3w>(0, 0) = cv::Vec3w(257 * 10 + 128, 257 * 10 + 129, 0);
    near.at<cv::Vec3w>(0, 1) = cv::Vec3w(65535, 1, 128);
    const QImage rounded = toQImage(near);
    QCOMPARE(qBlue(rounded.pixel(0, 0)), 10);
    QCOMPARE(qGreen(rounded.pixel(0, 0)), 11);
    QCOMPARE(qBlue(rounded.pixel(1, 0)), 255);
    QCOMPARE(qGreen(rounded.pixel(1, 0)), 0);
}

void TestBitDepth_sV::slotTestDecode_data()
{
    QTest::addColumn<QString>("pixFmt");
    QTest::addColumn<QString>("range");
    QTest::addColumn<int>("bits");
    QTest::newRow("8 bit limited") << "yuv420p" << "tv" << 8;
    QTest::newRow("8 bit full") << "yuv420p" << "pc" << 8;
    QTest::newRow("10 bit limited") << "yuv420p10le" << "tv" << 10;
    QTest::newRow("10 bit full") << "yuv420p10le" << "pc" << 10;
    QTest::newRow("12 bit limited") << "yuv444p12le" << "tv" << 12;
    QTest::newRow("12 bit full") << "yuv444p12le" << "pc" << 12;
    QTest::newRow("16 bit RGB") << "gbrp16le" << "pc" << 16;
}

void TestBitDepth_sV::slotTestDecode()
{
    QFETCH(QString, pixFmt);
    QFETCH(QString, range);
    QFETCH(int, bits);
    // Lossless (FFV1), so that only the conversion to and from YUV is measured
    const QString clip = m_dir.filePath(QString("ramp-%1-%2.mkv").arg(pixFmt, range));
    QStringList args = { "-i", m_dir.filePath("ramp16.png"), "-vf",
                         QString("scale=out_color_matrix=bt709:out_range=%1,format=%2").arg(range, pixFmt),
                         "-color_range", range, "-c:v", "ffv1" };
    if (!pixFmt.startsWith("gbr")) {
        args << "-colorspace" << "bt709";
    }
    QVERIFY(ffmpeg(args << clip));
    QCOMPARE(MediaInfo_sV::probe(clip).bitDepth, bits);

    const cv::Mat frame = decode(clip);
    QCOMPARE(frame.type(), CV_16UC3);
    QCOMPARE(frame.cols, W);
    // The same as the ffmpeg program decodes to 16-bit BGR
    QProcess p;
    p.start("ffmpeg", { "-hide_banner", "-loglevel", "error", "-i", clip, "-frames:v", "1",
                        "-f", "rawvideo", "-pix_fmt", "bgr48le", "-" });
    QVERIFY(p.waitForFinished(60000) && p.exitCode() == 0);
    QByteArray raw = p.readAllStandardOutput();
    QCOMPARE(raw.size(), W * H * 6);
    const cv::Mat reference(H, W, CV_16UC3, raw.data());
    const int codes = range == "tv" ? (219 << (bits - 8)) + 1 : (1 << bits);
    const int step = 65535 / (codes - 1);
    const double diff = cv::norm(frame, reference, cv::NORM_INF);
    QVERIFY2(diff <= step / 2 + 1, qPrintable(QString("%1 from ffmpeg's frame, code step %2").arg(diff).arg(step)));
    // Precision: about as many levels as the format has over the 1024 px (limited range: 219/255
    // of the codes for black to white); the ramp within a few code steps (the encoding dithers)
    const int expectedLevels = qMin(codes, W);
    const int found = levels(frame);
    QVERIFY2(found >= expectedLevels * 9 / 10, qPrintable(QString("%1 levels, expected about %2").arg(found).arg(expectedLevels)));
    if (bits == 8) {
        QVERIFY(found <= 256);
    }
    QVERIFY2(rampError(frame) < 65535 / 50, qPrintable(QString("Error %1").arg(rampError(frame))));
}

void TestBitDepth_sV::slotTestEncode_data()
{
    QTest::addColumn<int>("preset");
    QTest::addColumn<QString>("file");
    QTest::addColumn<int>("bits");
    QTest::newRow("ProRes") << int(MediaSink_sV::ProRes) << "prores.mov" << 10;
    QTest::newRow("HEVC 10 bit") << int(MediaSink_sV::HEVC10) << "hevc10.mp4" << 10;
    QTest::newRow("H.264") << int(MediaSink_sV::H264) << "h264.mp4" << 8;
}

void TestBitDepth_sV::slotTestEncode()
{
    QFETCH(int, preset);
    QFETCH(QString, file);
    QFETCH(int, bits);
    const QString path = m_dir.filePath(file);
    {
        MediaSink_sV sink(path, QSize(W, H), 25, 1, MediaSink_sV::Preset(preset));
        QCOMPARE(sink.bitDepth(), bits);
        for (int i = 0; i < 3; i++) {
            sink.write(ramp16());
        }
        sink.finish();
    }
    QCOMPARE(MediaInfo_sV::probe(path).bitDepth, bits);
    const cv::Mat frame = decode(path, 1);
    const int found = levels(frame);
    if (bits > 8) {
        // Limited range 10 bit: 877 codes from black to white
        QVERIFY2(found > 700, qPrintable(QString("%1 levels").arg(found)));
    } else {
        QVERIFY2(found <= 256, qPrintable(QString("%1 levels").arg(found)));
    }
    // Lossy, but close to the ramp
    const int error = rampError(frame);
    QVERIFY2(error < 65535 / 50, qPrintable(QString("Error %1").arg(error)));
}

void TestBitDepth_sV::slotTestEightBitSinkUnchanged()
{
    // 8-bit encoders: write(cv::Mat) is write(QImage) of the rounded frame
    cv::Mat frame = ramp16();
    cv::randu(frame.rowRange(0, H / 2), 0, 65535);
    const QString a = m_dir.filePath("mat.mkv");
    const QString b = m_dir.filePath("image.mkv");
    {
        MediaSink_sV sink(a, QSize(W, H), 25, 1, MediaSink_sV::FFV1);
        sink.write(frame);
        sink.finish();
    }
    {
        MediaSink_sV sink(b, QSize(W, H), 25, 1, MediaSink_sV::FFV1);
        sink.write(toQImage(frame));
        sink.finish();
    }
    QCOMPARE(cv::norm(decode(a), decode(b), cv::NORM_INF), 0.0);
}

void TestBitDepth_sV::slotTestImages()
{
    cv::Mat frame = ramp16();
    cv::randu(frame.rowRange(0, H / 2), 0, 65535);
    QVERIFY(ImagesRenderTarget_sV::supportsSixteenBit("f-%1.PNG"));
    QVERIFY(ImagesRenderTarget_sV::supportsSixteenBit("f-%1.tiff"));
    QVERIFY(!ImagesRenderTarget_sV::supportsSixteenBit("f-%1.jpg"));
    for (const QString &suffix : { "png", "tif", "jpg" }) {
        for (bool sixteen : { false, true }) {
            ImagesRenderTarget_sV target(nullptr);
            const QString dir = m_dir.filePath(QString("img-%1-%2").arg(suffix).arg(sixteen ? 16 : 8));
            target.setTargetDir(QDir(dir));
            QVERIFY(target.setFilenamePattern("f-%1." + suffix));
            target.setSixteenBit(sixteen);
            try {
                target.openRenderTarget();
                target.slotConsumeFrame(frame, 0);
            } catch (Error_sV &err) {
                QFAIL(qPrintable(QString("%1, %2 bit: %3").arg(suffix).arg(sixteen ? 16 : 8).arg(err.message())));
            }
            const cv::Mat read = cv::imread(QDir(dir).filePath("f-00001." + suffix).toStdString(), cv::IMREAD_UNCHANGED);
            QVERIFY(!read.empty());
            if (sixteen && suffix != "jpg") {
                // Lossless 16 bit
                QCOMPARE(read.type(), CV_16UC3);
                QCOMPARE(cv::norm(read, frame, cv::NORM_INF), 0.0);
            } else {
                QCOMPARE(read.type(), CV_8UC3);
                if (suffix != "jpg") {
                    // The 8-bit file is the 16-bit frame rounded (±0.5 of an 8-bit step)
                    cv::Mat read16;
                    read.convertTo(read16, CV_32F, 257);
                    cv::Mat frame32;
                    frame.convertTo(frame32, CV_32F);
                    QVERIFY(cv::norm(read16, frame32, cv::NORM_INF) <= 128.5);
                }
            }
        }
    }
}

void TestBitDepth_sV::slotTestImagesSource()
{
    // 16-bit PNG frames keep their values; 8-bit frames become v × 257
    cv::Mat frame = ramp16();
    cv::randu(frame.rowRange(0, H / 2), 0, 65535);
    const QString png16 = m_dir.filePath("src16.png");
    const QString png8 = m_dir.filePath("src8.png");
    QVERIFY(cv::imwrite(png16.toStdString(), frame));
    cv::Mat frame8;
    frame.convertTo(frame8, CV_8U, 1.0 / 257);
    QVERIFY(cv::imwrite(png8.toStdString(), frame8));

    Project_sV project;
    project.setProjectFilename(m_dir.filePath("images.sVproj"));
    project.loadFrameSource(new ImagesFrameSource_sV(&project, { png16, png8 }));
    const cv::Mat read16 = project.frameSource()->frameMat(0);
    QCOMPARE(read16.type(), CV_16UC3);
    QCOMPARE(cv::norm(read16, frame, cv::NORM_INF), 0.0);
    cv::Mat expected8;
    frame8.convertTo(expected8, CV_16U, 257);
    QCOMPARE(cv::norm(project.frameSource()->frameMat(1), expected8, cv::NORM_INF), 0.0);
    // Small frames are 16 bit as well
    QCOMPARE(project.frameSource()->frameMat(0, FrameSize_Small).type(), CV_16UC3);
}

void TestBitDepth_sV::slotTestProjectSetting()
{
    const QString file = m_dir.filePath("depth.sVproj");
    XmlProjectRW_sV rw;
    for (bool sixteen : { true, false }) {
        {
            Project_sV project;
            project.preferences()->imagesSixteenBit() = sixteen;
            rw.saveProject(&project, file);
        }
        std::unique_ptr<Project_sV> loaded(rw.loadProject(file));
        QCOMPARE(loaded->preferences()->imagesSixteenBit(), sixteen);
    }
}
