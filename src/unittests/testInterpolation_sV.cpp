#include "testInterpolation_sV.h"

#include "../interpolation/frameInterpolator_sV.h"
#include "../project/abstractFlowSource_sV.h"
#include "../project/interpolator_sV.h"
#include "../project/previewInterpolator_sV.h"
#include "../project/project_sV.h"
#include "../project/projectPreferences_sV.h"
#include "../project/videoFrameSource_sV.h"
#include "../project/xmlProjectRW_sV.h"
#include "flowField_sV.h"
#include "flowRW_sV.h"

#include <QProcess>

#include <opencv2/imgproc.hpp>
#include <opencv2/video/tracking.hpp>

#include <map>

namespace {

/// Frames and flows given by the test
class TestInput : public InterpolationInput_sV
{
public:
    std::vector<cv::Mat> frames;
    std::map<std::pair<int, int>, cv::Mat> flows;
    int frameReads = 0;

    int framesCount() const override { return int(frames.size()); }
    std::shared_ptr<const cv::Mat> frame(int n) override
    {
        frameReads++;
        return std::make_shared<const cv::Mat>(frames.at(size_t(n)));
    }
    std::shared_ptr<const cv::Mat> flow(int from, int to) override
    {
        if (flows.count({from, to}) == 0) {
            // DIS medium on grey 8-bit images, as FlowSourceOpenCV_sV
            cv::Mat g[2];
            for (int i = 0; i < 2; i++) {
                cv::Mat bgr8;
                frames.at(size_t(i == 0 ? from : to)).convertTo(bgr8, CV_8U, 255);
                cv::cvtColor(bgr8, g[i], cv::COLOR_BGR2GRAY);
            }
            cv::DISOpticalFlow::create(cv::DISOpticalFlow::PRESET_MEDIUM)->calc(g[0], g[1], flows[{from, to}]);
        }
        return std::make_shared<const cv::Mat>(flows[{from, to}]);
    }
};

/// Smooth texture with detail at several scales, values 0…1
cv::Mat texture(int w, int h)
{
    cv::Mat t(h, w, CV_32FC3);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            const float v = .5f + .2f * std::sin(x * .21f) * std::cos(y * .17f) + .15f * std::sin((x + 2 * y) * .05f)
                    + .1f * std::cos((3 * x - y) * .11f);
            t.at<cv::Vec3f>(y, x) = cv::Vec3f(v, .8f * v + .1f, 1 - v);
        }
    }
    return t;
}

/// \c image moved by (dx|dy)
cv::Mat shifted(const cv::Mat &image, float dx, float dy)
{
    cv::Mat m = (cv::Mat_<double>(2, 3) << 1, 0, dx, 0, 1, dy), out;
    cv::warpAffine(image, out, m, image.size(), cv::INTER_LINEAR, cv::BORDER_REPLICATE);
    return out;
}

double psnrInside(const cv::Mat &a, const cv::Mat &b, int border)
{
    const cv::Rect r(border, border, a.cols - 2 * border, a.rows - 2 * border);
    return cv::PSNR(a(r), b(r), 1.0);
}

void makeClip(const QString &file)
{
    QProcess p;
    p.start("ffmpeg", QStringList() << "-hide_banner" << "-loglevel" << "error" << "-y" << "-f" << "lavfi"
            << "-i" << "testsrc2=s=160x120:r=25:d=1" << "-c:v" << "libx264" << "-pix_fmt" << "yuv420p" << file);
    QVERIFY(p.waitForFinished(60000) && p.exitCode() == 0);
}

}

void TestInterpolation_sV::slotTestKnownShift()
{
    // B is A moved by d, and the flows are exact: F_AB = d, F_BA = −d. Then frame t is A moved by t·d.
    TestInput in;
    const cv::Mat a = texture(200, 150);
    in.frames = { a, shifted(a, 6, -3) };
    in.flows[{0, 1}] = cv::Mat(a.size(), CV_32FC2, cv::Scalar(6, -3));
    in.flows[{1, 0}] = cv::Mat(a.size(), CV_32FC2, cv::Scalar(-6, 3));
    const std::unique_ptr<FrameInterpolator_sV> fast = FrameInterpolator_sV::create(FrameInterpolator_sV::Mode::Fast);
    for (double t : { .25, .5, .8 }) {
        const cv::Mat out = fast->interpolate(in, t);
        QCOMPARE(out.type(), CV_32FC3);
        QCOMPARE(out.size(), a.size());
        const double psnr = psnrInside(out, shifted(a, float(6 * t), float(-3 * t)), 10);
        QVERIFY2(psnr > 45, qPrintable(QString("t = %1: PSNR %2 dB").arg(t).arg(psnr)));
    }
}

void TestInterpolation_sV::slotTestMovingSquare()
{
    // A bright 24×24 square on a textured background moves 8 px to the right; flow by DIS
    TestInput in;
    const cv::Mat background = texture(240, 160) * .5;
    for (int x0 : { 100, 108 }) {
        cv::Mat f = background.clone();
        cv::rectangle(f, cv::Rect(x0, 60, 24, 24), cv::Scalar(1, 1, 1), cv::FILLED);
        in.frames.push_back(f);
    }
    const cv::Mat out = FrameInterpolator_sV::create(FrameInterpolator_sV::Mode::Fast)->interpolate(in, .5);

    // Centre of the bright pixels (the background stays below 0.75)
    double sumX = 0, sumY = 0, count = 0;
    for (int y = 0; y < out.rows; y++) {
        for (int x = 0; x < out.cols; x++) {
            const cv::Vec3f v = out.at<cv::Vec3f>(y, x);
            const double w = std::max(0.0, (v[0] + v[1] + v[2]) / 3 - .75);
            sumX += w * x; sumY += w * y; count += w;
        }
    }
    QVERIFY(count > 0);
    const double cx = sumX / count - 11.5, cy = sumY / count - 11.5; // top left corner
    QVERIFY2(std::abs(cx - 104) < .5 && std::abs(cy - 60) < .5, qPrintable(QString("square at %1|%2").arg(cx).arg(cy)));
}

void TestInterpolation_sV::slotTestBlendNearest()
{
    TestInput in;
    in.frames = { cv::Mat(10, 10, CV_32FC3, cv::Scalar(0, .2, 1)), cv::Mat(10, 10, CV_32FC3, cv::Scalar(1, .6, 0)) };
    const cv::Mat blend = FrameInterpolator_sV::create(FrameInterpolator_sV::Mode::Blend)->interpolate(in, .25);
    const cv::Vec3f b = blend.at<cv::Vec3f>(5, 5);
    QVERIFY(std::abs(b[0] - .25f) < 1e-6 && std::abs(b[1] - .3f) < 1e-6 && std::abs(b[2] - .75f) < 1e-6);
    const std::unique_ptr<FrameInterpolator_sV> nearest = FrameInterpolator_sV::create(FrameInterpolator_sV::Mode::Nearest);
    QCOMPARE(nearest->interpolate(in, .49).at<cv::Vec3f>(0, 0)[0], 0.f);
    QCOMPARE(nearest->interpolate(in, .5).at<cv::Vec3f>(0, 0)[0], 1.f);
    QVERIFY(in.flows.empty()); // neither computes flow
}

void TestInterpolation_sV::slotTestWholeFrameAndRange()
{
    TestInput in;
    in.frames = { texture(20, 20), texture(20, 20) * .5, texture(20, 20) * .25 };
    const std::unique_ptr<FrameInterpolator_sV> fast = FrameInterpolator_sV::create(FrameInterpolator_sV::Mode::Fast);
    // Within 0.001 of a source frame: that frame, no flow
    QCOMPARE(cv::norm(fast->interpolate(in, 1.0004), in.frames[1], cv::NORM_INF), 0.0);
    QCOMPARE(cv::norm(fast->interpolate(in, 1.9996), in.frames[2], cv::NORM_INF), 0.0);
    QVERIFY(in.flows.empty());
    QVERIFY_THROWS_EXCEPTION(InterpolationError_sV, fast->interpolate(in, 2.01));
    QVERIFY_THROWS_EXCEPTION(InterpolationError_sV, fast->interpolate(in, -0.5));
    QCOMPARE(cv::norm(fast->interpolate(in, 2), in.frames[2], cv::NORM_INF), 0.0);
}

void TestInterpolation_sV::slotTestModeNames()
{
    for (InterpolationType type : { InterpolationType_Fast, InterpolationType_Blend, InterpolationType_Nearest }) {
        bool ok = false;
        QCOMPARE(int(interpolationFromName(interpolationName(type), &ok)), int(type));
        QVERIFY(ok);
    }
    QCOMPARE(interpolationName(InterpolationType_Fast), QString("fast"));
    bool ok = true;
    interpolationFromName("twoway", &ok);
    QVERIFY(!ok);
    // Up to project version 2.8: Forward 0, Forward (new) 1, Two-way 10, Two-way (new) 11, Bézier 20, None 30, Nearest 40
    for (int flowMode : { 0, 1, 10, 11, 20 }) {
        QCOMPARE(int(interpolationFromLegacy(flowMode)), int(InterpolationType_Fast));
    }
    QCOMPARE(int(interpolationFromLegacy(30)), int(InterpolationType_Blend));
    QCOMPARE(int(interpolationFromLegacy(40)), int(InterpolationType_Nearest));
}

void TestInterpolation_sV::slotTestOldProjects_data()
{
    QTest::addColumn<QString>("stored");
    QTest::addColumn<int>("mode");
    QTest::addColumn<QString>("written");
    QTest::newRow("forward") << "0" << int(InterpolationType_Fast) << "fast";
    QTest::newRow("forward new") << "1" << int(InterpolationType_Fast) << "fast";
    QTest::newRow("twoway") << "10" << int(InterpolationType_Fast) << "fast";
    QTest::newRow("twoway new") << "11" << int(InterpolationType_Fast) << "fast";
    QTest::newRow("bezier") << "20" << int(InterpolationType_Fast) << "fast";
    QTest::newRow("none") << "30" << int(InterpolationType_Blend) << "blend";
    QTest::newRow("nearest") << "40" << int(InterpolationType_Nearest) << "nearest";
    QTest::newRow("name") << "blend" << int(InterpolationType_Blend) << "blend";
    QTest::newRow("unknown name") << "quality" << int(InterpolationType_Fast) << "fast";
}

void TestInterpolation_sV::slotTestOldProjects()
{
    QFETCH(QString, stored);
    QFETCH(int, mode);
    QFETCH(QString, written);

    XmlProjectRW_sV rw;
    const QString file = m_dir.filePath("old.sVproj");
    {
        Project_sV project;
        rw.saveProject(&project, file);
    }
    QFile f(file);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QString xml = QString::fromUtf8(f.readAll());
    f.close();
    QVERIFY(xml.contains("<renderInterpolationType type=\"fast\"/>"));
    xml.replace("<renderInterpolationType type=\"fast\"/>", QString("<renderInterpolationType type=\"%1\"/>").arg(stored));
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(xml.toUtf8());
    f.close();

    std::unique_ptr<Project_sV> loaded(rw.loadProject(file));
    QCOMPARE(int(loaded->preferences()->renderInterpolationType()), mode);
    rw.saveProject(loaded.get(), file);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QVERIFY(QString::fromUtf8(f.readAll()).contains(QString("<renderInterpolationType type=\"%1\"/>").arg(written)));
}

void TestInterpolation_sV::slotTestEditedFlow()
{
    const QString clip = m_dir.filePath("interp.mp4");
    makeClip(clip);
    Project_sV project;
    project.setProjectFilename(m_dir.filePath("interp.sVproj"));
    project.loadFrameSource(new VideoFrameSource_sV(&project, clip));

    const cv::Mat computed = Interpolator_sV::interpolateMat(&project, 3.5, InterpolationType_Fast, FrameSize_Orig);
    QCOMPARE(computed.type(), CV_32FC3);
    QCOMPARE(computed.cols, 160);

    // Edited flow: 12 px to the right everywhere (both directions)
    AbstractFlowSource_sV *flow = project.flowSource();
    flow->exportForEditing(3, FrameSize_Orig);
    for (auto pair : { std::make_pair(3, 4), std::make_pair(4, 3) }) {
        FlowField_sV field(160, 120);
        for (int y = 0; y < 120; y++) {
            for (int x = 0; x < 160; x++) {
                field.setX(x, y, pair.first < pair.second ? 12.f : -12.f);
                field.setY(x, y, 0.f);
            }
        }
        QThread::msleep(20); // a new modification time
        FlowRW_sV::save(flow->flowPath(pair.first, pair.second, FrameSize_Orig).toStdString(), &field);
    }
    const cv::Mat edited = Interpolator_sV::interpolateMat(&project, 3.5, InterpolationType_Fast, FrameSize_Orig);

    // The same frames with the constant flow through the core
    TestInput in;
    in.frames = { Interpolator_sV::toMat(project.frameSource()->frameAt(3, FrameSize_Orig)),
                  Interpolator_sV::toMat(project.frameSource()->frameAt(4, FrameSize_Orig)) };
    in.flows[{0, 1}] = cv::Mat(120, 160, CV_32FC2, cv::Scalar(12, 0));
    in.flows[{1, 0}] = cv::Mat(120, 160, CV_32FC2, cv::Scalar(-12, 0));
    const cv::Mat expected = FrameInterpolator_sV::create(FrameInterpolator_sV::Mode::Fast)->interpolate(in, .5);
    QVERIFY(cv::norm(edited, expected, cv::NORM_INF) < 2e-3); // flow files are half float
    QVERIFY(cv::norm(edited, computed, cv::NORM_INF) > .1);

    // 8-bit conversions round trip
    const QImage frame = project.frameSource()->frameAt(3, FrameSize_Orig);
    QCOMPARE(Interpolator_sV::toImage(Interpolator_sV::toMat(frame)), frame.convertToFormat(QImage::Format_RGB32));
}

void TestInterpolation_sV::slotTestPlaybackPositions()
{
    // The timeline preview takes the source position of each output frame from the same code
    // as rendering (spec 003 B14)
    const QString clip = m_dir.filePath("playback.mp4");
    makeClip(clip);
    Project_sV project;
    project.setProjectFilename(m_dir.filePath("playback.sVproj"));
    project.loadFrameSource(new VideoFrameSource_sV(&project, clip));
    // Slow motion, then faster than the source, then beyond the end of the source (clamped)
    project.nodes()->add(Node_sV(0.4, 0));
    project.nodes()->add(Node_sV(2.4, .3));
    project.nodes()->add(Node_sV(2.8, .8));
    project.nodes()->add(Node_sV(3.3, 1.5));

    RenderPreferences_sV prefs;
    prefs.fps() = Fps_sV(30, 1);
    for (qreal from : { 0.4, 1.2345 }) {
        const qreal snapped = project.snapToOutFrame(from, false, prefs.fps(), nullptr);
        const QList<qreal> times = Project_sV::outputTimes(snapped, project.nodes()->endTime(), prefs.fps());
        QVERIFY(times.size() > 20);
        QVERIFY(qAbs(times.first() - from) < 1/30.);
        for (qreal t : times) {
            const float position = project.sourceFrameAt(t);
            QCOMPARE(position, project.planFrame(t, prefs).sourceFrame);
            QVERIFY(position >= 0 && position <= 24);
        }
    }
    // Outside the curve: the nearest end
    QCOMPARE(project.sourceFrameAt(0), project.sourceFrameAt(0.4));
    QCOMPARE(project.sourceFrameAt(9), 24.f);
}

void TestInterpolation_sV::slotTestPreviewInterpolator()
{
    const QString clip = m_dir.filePath("preview.mp4");
    makeClip(clip);
    Project_sV project;
    project.setProjectFilename(m_dir.filePath("preview.sVproj"));
    project.setCacheNextToProject(true);
    project.loadFrameSource(new VideoFrameSource_sV(&project, clip));
    AbstractFrameSource_sV *source = project.frameSource();
    source->initialize();
    QTRY_VERIFY_WITH_TIMEOUT(source->initialized(), 60000);

    QCOMPARE(PreviewInterpolator_sV::nearestIndex(source, 3.49), 3);
    QCOMPARE(PreviewInterpolator_sV::nearestIndex(source, 3.5), 4);
    QCOMPARE(PreviewInterpolator_sV::nearestIndex(source, -2), 0);
    QCOMPARE(PreviewInterpolator_sV::nearestIndex(source, 100), 24);

    PreviewInterpolator_sV preview(source);
    // Whole frames are the proxy frames
    QCOMPARE(preview.frameAt(3), source->previewFrame(3).convertToFormat(QImage::Format_RGB32));
    QCOMPARE(preview.frameAt(100), source->previewFrame(24).convertToFormat(QImage::Format_RGB32));
    QCOMPARE(PreviewInterpolator_sV::nearestFrame(source, 3.4), source->previewFrame(3));

    // In between: close to the rendered frame (Fast interpolation of the source frames)
    for (double position : { 3.5, 3.25, 10.7 }) {
        const cv::Mat smooth = Interpolator_sV::toMat(preview.frameAt(position));
        const cv::Mat rendered = Interpolator_sV::interpolateMat(&project, position, InterpolationType_Fast, FrameSize_Orig);
        QCOMPARE(smooth.size(), rendered.size()); // 160×120: the proxy is not larger than the source
        const double psnr = psnrInside(smooth, rendered, 8);
        QVERIFY2(psnr > 28, qPrintable(QString("position %1: PSNR %2 dB").arg(position).arg(psnr)));
        // and better than the nearest frame
        const cv::Mat nearest = Interpolator_sV::toMat(PreviewInterpolator_sV::nearestFrame(source, position));
        QVERIFY2(psnr > psnrInside(nearest, rendered, 8),
                 qPrintable(QString("position %1: %2 dB").arg(position).arg(psnr)));
    }
}
