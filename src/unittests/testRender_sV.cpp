#include "testRender_sV.h"
#include "../project/abstractRenderTarget_sV.h"
#include "../project/interpolator_sV.h"
#include "../project/project_sV.h"
#include "../project/renderQueue_sV.h"
#include "../project/renderTask_sV.h"
#include "../project/shutterFunctionList_sV.h"
#include "../project/shutterFunction_sV.h"
#include "../project/shutterPreset_sV.h"
#include "../project/abstractFrameSource_sV.h"
#include "../project/videoFrameSource_sV.h"
#include "flowField_sV.h"

#include <QProcess>

#include <atomic>
#include <memory>
#include <random>
#include <thread>
#include <vector>

namespace {

/// Keeps the rendered frames in memory; can stop the task after some frames
class CollectingTarget : public AbstractRenderTarget_sV
{
public:
    CollectingTarget(RenderTask_sV *task) : AbstractRenderTarget_sV(task) {}
    void openRenderTarget() override {}
    void closeRenderTarget() override { closed = true; }
    void slotConsumeFrame(const cv::Mat &image, const int frameNumber) override
    {
        frames.append(image.clone());
        numbers.append(frameNumber);
        if (stopAfter > 0 && frames.size() == stopAfter) {
            renderTask()->slotStopRendering();
        }
    }
    QList<cv::Mat> frames;
    QList<int> numbers;
    int stopAfter = 0;
    bool closed = false;
};

std::unique_ptr<Project_sV> makeProject(const QString &clip, const QString &projectFile, bool shutter)
{
    std::unique_ptr<Project_sV> project(new Project_sV);
    project->setProjectFilename(projectFile);
    project->loadFrameSource(new VideoFrameSource_sV(project.get(), clip));
    // 40 % speed: most output frames are interpolated; the curve ends on the last source frame,
    // so motion blur reaches past it there
    project->nodes()->add(Node_sV(0, 0));
    project->nodes()->add(Node_sV(2, .96));
    if (shutter) {
        ShutterFunction_sV *f = project->shutterFunctions()->addFunction(ShutterFunction_sV("return 0.5;"), true);
        (*project->nodes())[0].setShutterFunctionID(f->id());
    }
    return project;
}

/// Renders the whole curve at 25 fps with \c threads workers
QList<cv::Mat> render(Project_sV *project, int threads, MotionblurType blur, int stopAfter = 0,
                     QString *endSignal = nullptr)
{
    RenderTask_sV task(project);
    task.renderPreferences().setFps(Fps_sV(25, 1));
    task.renderPreferences().size = FrameSize_Orig;
    task.renderPreferences().interpolation = InterpolationType_Fast;
    task.renderPreferences().motionblur = blur;
    task.renderPreferences().threads = threads;
    task.setTimeRange(project->nodes()->startTime(), project->nodes()->endTime());
    CollectingTarget *target = new CollectingTarget(&task);
    target->stopAfter = stopAfter;
    task.setRenderTarget(target);
    QString end;
    QObject::connect(&task, &RenderTask_sV::signalRenderingFinished, [&](const QString &) { end += "finished"; });
    QObject::connect(&task, &RenderTask_sV::signalRenderingStopped, [&](const QString &) { end += "stopped"; });
    QObject::connect(&task, &RenderTask_sV::signalRenderingAborted, [&](const QString &r) { end += "aborted: " + r; });
    task.requestWork();
    task.slotContinueRendering();
    if (endSignal != nullptr) {
        *endSignal = end;
    }
    // Frame numbers in order, no gaps
    for (int i = 0; i < target->numbers.size(); i++) {
        if (target->numbers.at(i) != target->numbers.at(0) + i) {
            qWarning() << "Frame numbers out of order:" << target->numbers;
            return {};
        }
    }
    return target->frames;
}

}

void TestRender_sV::initTestCase()
{
    QVERIFY(m_dir.isValid());
    m_clip = m_dir.filePath("render.mp4");
    QProcess p;
    p.start("ffmpeg", QStringList() << "-hide_banner" << "-loglevel" << "error" << "-y" << "-f" << "lavfi"
            << "-i" << "testsrc2=s=160x120:r=25:d=1" << "-c:v" << "libx264" << "-pix_fmt" << "yuv420p" << m_clip);
    QVERIFY(p.waitForFinished(60000) && p.exitCode() == 0);
}

void TestRender_sV::slotTestReorderBuffer()
{
    // Results put by several threads in random order are taken in order
    ReorderBuffer_sV<int> buffer;
    const int count = 400;
    std::vector<int> order(count);
    for (int i = 0; i < count; i++) {
        order[i] = i;
    }
    std::shuffle(order.begin(), order.end(), std::mt19937(42));
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; t++) {
        threads.emplace_back([&, t]() {
            for (int i = t; i < count; i += 4) {
                buffer.put(order[i], order[i] * 10);
            }
        });
    }
    int value = -1;
    for (int i = 0; i < count; i++) {
        QVERIFY(buffer.takeNext(value, 5000));
        QCOMPARE(value, i * 10);
    }
    for (std::thread &t : threads) {
        t.join();
    }
    QCOMPARE(buffer.next(), count);
    QCOMPARE(buffer.waiting(), 0);

    // A later result does not make the missing one available
    buffer.put(count + 1, 1);
    QVERIFY(!buffer.takeNext(value, 10));
    QCOMPARE(buffer.waiting(), 1);
    buffer.put(count, 2);
    QVERIFY(buffer.takeNext(value, 10));
    QCOMPARE(value, 2);
    QVERIFY(buffer.takeNext(value, 10));
    QCOMPARE(value, 1);
}

void TestRender_sV::slotTestWorkQueueClose()
{
    WorkQueue_sV<int> queue;
    std::atomic<int> popped(0);
    std::vector<std::thread> workers;
    for (int t = 0; t < 3; t++) {
        workers.emplace_back([&]() {
            int job;
            while (queue.pop(job)) {
                popped++;
            }
        });
    }
    for (int i = 0; i < 10; i++) {
        queue.push(i);
    }
    while (popped < 10) {
        std::this_thread::yield();
    }
    queue.close(); // wakes the waiting workers; they end
    for (std::thread &w : workers) {
        w.join();
    }
    QCOMPARE(popped.load(), 10);
    int job;
    QVERIFY(!queue.pop(job));
}

void TestRender_sV::slotTestFlowComputedOnce()
{
    std::unique_ptr<Project_sV> project = makeProject(m_clip, m_dir.filePath("once.sVproj"), false);
    // All threads get the same field: one computation, the others wait for it
    const int n = 8;
    std::vector<std::shared_ptr<const FlowField_sV>> fields(n);
    std::vector<std::thread> threads;
    std::atomic<bool> go(false);
    for (int i = 0; i < n; i++) {
        threads.emplace_back([&, i]() {
            while (!go) {
                std::this_thread::yield();
            }
            fields[i] = project->requestFlow(7, 8, FrameSize_Orig);
        });
    }
    go = true;
    for (std::thread &t : threads) {
        t.join();
    }
    for (int i = 0; i < n; i++) {
        QVERIFY(fields[i] != nullptr);
        QCOMPARE(fields[i].get(), fields[0].get());
    }
}

void TestRender_sV::slotTestWorkersSameOutput_data()
{
    QTest::addColumn<int>("blur");
    QTest::newRow("no blur") << -1;
    QTest::newRow("stacking") << int(MotionblurType_Stacking);
    QTest::newRow("nearest") << int(MotionblurType_Nearest);
}

void TestRender_sV::slotTestWorkersSameOutput()
{
    QFETCH(int, blur);
    // Each run with its own project, so that the second does not only take frames from the cache
    QList<QList<cv::Mat>> runs;
    for (int threads : { 1, 4 }) {
        std::unique_ptr<Project_sV> project = makeProject(
                    m_clip, m_dir.filePath(QString("same-%1-%2.sVproj").arg(blur).arg(threads)), blur >= 0);
        runs.append(render(project.get(), threads, blur >= 0 ? MotionblurType(blur) : MotionblurType_Stacking));
    }
    QCOMPARE(runs.at(0).size(), 50); // 2 s at 25 fps, the end excluded
    QCOMPARE(runs.at(1).size(), runs.at(0).size());
    for (int i = 0; i < runs.at(0).size(); i++) {
        QVERIFY2(cv::norm(runs.at(0).at(i), runs.at(1).at(i), cv::NORM_INF) == 0, qPrintable(QString("Frame %1 differs").arg(i)));
    }
    if (blur == MotionblurType_Stacking) {
        // Blurred frames differ from the sharp ones
        std::unique_ptr<Project_sV> sharp = makeProject(m_clip, m_dir.filePath("sharp.sVproj"), false);
        const QList<cv::Mat> sharpFrames = render(sharp.get(), 4, MotionblurType_Stacking);
        QCOMPARE(sharpFrames.size(), runs.at(0).size());
        QVERIFY(cv::norm(sharpFrames.at(20), runs.at(0).at(20), cv::NORM_INF) > 0);
    }
}

void TestRender_sV::slotTestStopFlag()
{
    std::unique_ptr<Project_sV> project = makeProject(m_clip, m_dir.filePath("flag.sVproj"), false);
    std::atomic<bool> stop(true);
    // Stopped: no flow is computed for an interpolated frame
    QVERIFY_THROWS_EXCEPTION(Error_sV, Interpolator_sV::interpolateMat(project.get(), 10.5, InterpolationType_Fast,
                                                                      FrameSize_Orig, &stop));
    // Source frames and blending need no flow
    QCOMPARE(Interpolator_sV::interpolateMat(project.get(), 10.5, InterpolationType_Blend, FrameSize_Orig, &stop).cols, 160);
    stop = false;
    QCOMPARE(Interpolator_sV::interpolateMat(project.get(), 10.5, InterpolationType_Fast, FrameSize_Orig, &stop).cols, 160);
}

void TestRender_sV::slotTestStopRender()
{
    std::unique_ptr<Project_sV> project = makeProject(m_clip, m_dir.filePath("stop.sVproj"), false);
    QString end;
    const QList<cv::Mat> frames = render(project.get(), 4, MotionblurType_Stacking, 5, &end);
    // The frames written so far stay, in order; exactly one end signal
    QCOMPARE(end, QString("stopped"));
    QVERIFY(frames.size() >= 5);
    QVERIFY(frames.size() < 50);
}

void TestRender_sV::slotTestShutterPresetWeights()
{
    // Weights over one frame interval (spec 003, B13)
    const int n = 16;
    const QVector<float> off = ShutterPreset_sV::weightsOverInterval(ShutterPreset_sV::Off, n);
    const QVector<float> film = ShutterPreset_sV::weightsOverInterval(ShutterPreset_sV::Film180, n);
    const QVector<float> full = ShutterPreset_sV::weightsOverInterval(ShutterPreset_sV::Long360, n);
    const QVector<float> trail = ShutterPreset_sV::weightsOverInterval(ShutterPreset_sV::Trail, n);
    for (int i = 0; i < n; i++) {
        QCOMPARE(off.at(i), 0.f);
        // 180°: the first half of the interval, equal weights
        QCOMPARE(film.at(i), i < n/2 ? 1.f : 0.f);
        // 360°: all samples
        QCOMPARE(full.at(i), 1.f);
        // Trail: all weighted, and weights decrease towards the past (the start of the exposure)
        QVERIFY(trail.at(i) > 0);
        if (i > 0) {
            QVERIFY(trail.at(i) > trail.at(i-1));
        }
    }
    // The trail lasts two intervals and fades out
    const QVector<float> trail2 = ShutterPreset_sV::weightsOverInterval(ShutterPreset_sV::Trail, 2*n, 2);
    QVERIFY(trail2.last() > 0.9f);
    QVERIFY(trail2.first() < 0.1f);

    // The preset is recognised from its code; an edited marker makes it a custom function
    for (ShutterPreset_sV::Preset p : { ShutterPreset_sV::Film180, ShutterPreset_sV::Long360, ShutterPreset_sV::Trail }) {
        QCOMPARE(ShutterPreset_sV::fromCode(ShutterPreset_sV::code(p, 200)), p);
    }
    QCOMPARE(ShutterPreset_sV::fromCode("return 0.5*dy;"), ShutterPreset_sV::Custom);
    QCOMPARE(ShutterPreset_sV::fromCode("// slowmoVideo preset: nothing\nreturn dy;"), ShutterPreset_sV::Custom);
    QVERIFY(ShutterFunction_sV(ShutterPreset_sV::code(ShutterPreset_sV::Trail, 25)).fadesOut());
    QVERIFY(!ShutterFunction_sV(ShutterPreset_sV::code(ShutterPreset_sV::Long360, 25)).fadesOut());
}

void TestRender_sV::slotTestShutterPresetLength()
{
    // A preset's exposure is a fraction of the frame interval in source frames, also when the
    // render frame rate differs from the source (25 fps source, 60 fps render)
    std::unique_ptr<Project_sV> project = makeProject(m_clip, m_dir.filePath("presets.sVproj"), false);
    const double sourceFps = project->frameSource()->fps()->fps();
    QCOMPARE(sourceFps, 25.0);
    RenderPreferences_sV prefs;
    prefs.setFps(Fps_sV(60, 1));
    for (ShutterPreset_sV::Preset p : { ShutterPreset_sV::Film180, ShutterPreset_sV::Long360, ShutterPreset_sV::Trail }) {
        ShutterFunction_sV *f = project->shutterFunctions()->presetFunction(p, sourceFps);
        QVERIFY(f != nullptr);
        QCOMPARE(f->id(), ShutterPreset_sV::key(p));
        QCOMPARE(project->shutterFunctions()->presetFunction(p, sourceFps), f); // added once
        (*project->nodes())[0].setShutterFunctionID(f->id());
        const qreal t = 1;
        const Project_sV::FramePlan plan = project->planFrame(t, prefs);
        const double dy = project->nodes()->sourceTime(t + 1/60.) - project->nodes()->sourceTime(t);
        QVERIFY(plan.blur);
        QVERIFY(qAbs((plan.blurEnd - plan.sourceFrame) - ShutterPreset_sV::length(p) * dy * sourceFps) < 1e-4);
        QCOMPARE(plan.blurFadesOut, p == ShutterPreset_sV::Trail);
    }
    QVERIFY(project->shutterFunctions()->presetFunction(ShutterPreset_sV::Off, sourceFps) == nullptr);
}

void TestRender_sV::slotTestTrailWeights()
{
    // The trail preset weights the stacked frames; without the marker the same code is a uniform mean
    std::unique_ptr<Project_sV> project = makeProject(m_clip, m_dir.filePath("trail.sVproj"), false);
    const QString trailCode = ShutterPreset_sV::code(ShutterPreset_sV::Trail, 25);
    QString uniformCode = trailCode;
    uniformCode.replace(ShutterPreset_sV::marker, "// ");
    ShutterFunction_sV *trail = project->shutterFunctions()->addFunction(ShutterFunction_sV(trailCode), true);
    ShutterFunction_sV *uniform = project->shutterFunctions()->addFunction(ShutterFunction_sV(uniformCode), true);
    RenderPreferences_sV prefs;
    prefs.setFps(Fps_sV(25, 1));
    prefs.size = FrameSize_Orig;
    prefs.interpolation = InterpolationType_Fast;
    prefs.motionblur = MotionblurType_Stacking;

    (*project->nodes())[0].setShutterFunctionID(trail->id());
    const Project_sV::FramePlan trailPlan = project->planFrame(0.4, prefs);
    (*project->nodes())[0].setShutterFunctionID(uniform->id());
    const Project_sV::FramePlan uniformPlan = project->planFrame(0.4, prefs);
    QVERIFY(trailPlan.blurFadesOut);
    QVERIFY(!uniformPlan.blurFadesOut);
    QCOMPARE(trailPlan.blurEnd, uniformPlan.blurEnd);

    const cv::Mat a = project->renderFrame(trailPlan, prefs);
    const cv::Mat b = project->renderFrame(uniformPlan, prefs);
    const cv::Mat newest = project->renderFrame(Project_sV::FramePlan{0.4, trailPlan.blurEnd}, prefs);
    QCOMPARE(a.type(), CV_16UC3);
    // The trail is closer to the newest moment of the exposure than the uniform mean
    QVERIFY(cv::norm(a, newest, cv::NORM_L1) < cv::norm(b, newest, cv::NORM_L1));
    QVERIFY(cv::norm(a, b, cv::NORM_L1) > 0);
}
