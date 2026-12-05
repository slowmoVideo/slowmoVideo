/*
 * 2014 Valery Brasseur <vbrasseur@gmail.com>
 */

#include "renderTask_sV.h"
#include "cache_sV.h"
#include "renderQueue_sV.h"
#include "abstractFrameSource_sV.h"
#include "abstractRenderTarget_sV.h"
#include "emptyFrameSource_sV.h"

#include <QCoreApplication>
#include <QImage>
#include <QMetaObject>
#include <QTimer>
#include <QEventLoop>

#include <thread>

#include <vector>

#include <QThread>
#include <QDebug>
#include "project_sV.h"
#include "nodeList_sV.h"
#include "../lib/defs_sV.hpp"
#include "projectPreferences_sV.h"
#include "imagesRenderTarget_sV.h"
#include "exportVideoRenderTarget.h"

RenderTask_sV::RenderTask_sV(Project_sV *project) :
//m_project(project),
m_renderTarget(NULL),
m_renderTimeElapsed(0),
m_stopRendering(false),
m_prevTime(-1)
{
    //m_project->setupProjectDir();
    m_project = project;
    

    m_timeStart = m_project->nodes()->startTime();
    m_timeEnd = m_project->nodes()->endTime();
    
    m_nextFrameTime = m_project->nodes()->startTime();
    
    _working =false;
    
}

namespace {
/// Output time of a render section tag. "<Start>" and "<End>" (or a translation)
/// stand for the start or end of the curve.
qreal tagTime(const Project_sV *project, const QString &name, bool start)
{
    for (const Tag_sV &tag : *project->tags()) {
        if (tag.axis() == TagAxis_Output && tag.description() == name) {
            return tag.time();
        }
    }
    if (name.isEmpty() || (name.startsWith("<") && name.endsWith(">"))) {
        return start ? project->nodes()->startTime() : project->nodes()->endTime();
    }
    throw Error_sV(QObject::tr("The render section starts or ends at the tag \"%1\", but the curve has no output tag with this name.").arg(name));
}
}

RenderTask_sV *RenderTask_sV::fromProjectPreferences(Project_sV *project) noexcept(false)
{
    ProjectPreferences_sV *prefs = project->preferences();
    if (project->nodes()->size() < 2) {
        throw Error_sV(QObject::tr("The curve needs at least two nodes to be rendered."));
    }

    // Empty until the rendering dialog is accepted once; the dialog then preselects video
    const QString target = prefs->renderTarget().isEmpty() ? QString("video") : prefs->renderTarget();
    if (target == "images") {
        if (prefs->imagesOutputDir().isEmpty()) {
            throw Error_sV(QObject::tr("No output folder set for the image sequence."));
        }
        if (!prefs->imagesFilenamePattern().contains("%1")) {
            throw Error_sV(QObject::tr("The file name pattern \"%1\" for the image sequence must contain %2 for the frame number.")
                           .arg(prefs->imagesFilenamePattern(), "%1"));
        }
    } else if (target == "video") {
        if (prefs->videoFilename().isEmpty()) {
            throw Error_sV(QObject::tr("No output video file set."));
        }
    } else {
        throw Error_sV(QObject::tr("Unknown render target \"%1\" (video or images).").arg(target));
    }

    // Section, checked before the task exists
    qreal start = project->nodes()->startTime();
    qreal end = project->nodes()->endTime();
    const QString mode = prefs->renderSectionMode();
    // "expr": a custom section, as the rendering dialog and older versions store it; "time" was
    // used by `render --start/--end` before (003 B15)
    if (mode == "expr" || mode == "time") {
        start = project->toOutTime(prefs->renderStartTime(), prefs->renderFPS());
        end = project->toOutTime(prefs->renderEndTime(), prefs->renderFPS());
    } else if (mode == "tags") {
        start = tagTime(project, prefs->renderStartTag(), true);
        end = tagTime(project, prefs->renderEndTag(), false);
    }
    start = qMax(start, project->nodes()->startTime());
    end = qMin(end, project->nodes()->endTime());
    if (end <= start) {
        throw Error_sV(QObject::tr("The render section is empty: it ends (%1 s) before it starts (%2 s).")
                       .arg(end).arg(start));
    }

    RenderTask_sV *task = new RenderTask_sV(project);
    task->renderPreferences().setFps(prefs->renderFPS());
    task->renderPreferences().size = prefs->renderFrameSize();
    task->renderPreferences().interpolation = prefs->renderInterpolationType();
    task->renderPreferences().motionblur = prefs->renderMotionblurType();
    task->setTimeRange(start, end);

    if (target == "images") {
        ImagesRenderTarget_sV *renderTarget = new ImagesRenderTarget_sV(task);
        renderTarget->setFilenamePattern(prefs->imagesFilenamePattern());
        renderTarget->setTargetDir(prefs->imagesOutputDir());
        renderTarget->setSkipExisting(prefs->imagesSkipExisting());
        renderTarget->setSixteenBit(prefs->imagesSixteenBit());
        task->setRenderTarget(renderTarget);
    } else {
        exportVideoRenderTarget *renderTarget = new exportVideoRenderTarget(task);
        renderTarget->setTargetFile(prefs->videoFilename());
        renderTarget->setVcodec(prefs->videoCodec());
        renderTarget->setCodecOptions(prefs->videoCodecOptions());
        task->setRenderTarget(renderTarget);
    }
    return task;
}

//TODO:
RenderTask_sV::~RenderTask_sV()
{
    if (m_renderTarget != NULL) { delete m_renderTarget; }
}

/**
 * let run the thread !
 */
void RenderTask_sV::requestWork()
{
    _working = true;
    m_stopRendering = false;
    qDebug()<<"rendering worker start in Thread "<<thread()->currentThreadId();
}

/**
 * Stops the render loop after the frames in progress; called from any thread
 */
void RenderTask_sV::slotStopRendering()
{
    if (_working) {
        m_stopRendering = true;
    }
}

#pragma mark - 
#pragma mark progress dialog

/**
 * setup the progress dialog
 */
void RenderTask_sV::setupProgress(QString desc, int taskSize)
{
	//qDebug() << "setup progress call " << desc << " size " << taskSize;
	currentProgress = 0;
	emit signalNewTask(desc,taskSize);
}

/**
 *  update progress dialog from outside
 */
void RenderTask_sV::updateProgress(int value)
{
	//qDebug() << "updateProgress call " << value;
	currentProgress = value;
    emit signalTaskProgress(value );
}

void RenderTask_sV::stepProgress(int step)
{
	//qDebug() << "stepProgress call " << step;
	currentProgress+=step;
    emit signalTaskProgress(currentProgress );
}

void RenderTask_sV::updateMessage(QString desc)
{
	emit signalItemDesc(desc);
}

#pragma mark - 
#pragma mark set/get task

void RenderTask_sV::setRenderTarget(AbstractRenderTarget_sV *renderTarget)
{
    Q_ASSERT(renderTarget != NULL);
    
    if (m_renderTarget != NULL && m_renderTarget != renderTarget) {
        delete m_renderTarget;
    }
    m_renderTarget = renderTarget;
}

void RenderTask_sV::setTimeRange(qreal start, qreal end)
{
    Q_ASSERT(start <= end);
    Q_ASSERT(start >= m_project->nodes()->startTime());
    Q_ASSERT(end <= m_project->nodes()->endTime());
    
    m_timeStart = start;
    m_timeEnd = end;
}

void RenderTask_sV::setTimeRange(QString start, QString end)
{
    Q_ASSERT(m_prefs.fpsSetByUser());
    m_timeStart = m_project->toOutTime(start, m_prefs.fps());
    m_timeEnd = m_project->toOutTime(end, m_prefs.fps());
    Q_ASSERT(m_timeStart < m_timeEnd);
}

int RenderTask_sV::framesTotal() const
{
    const qreal start = m_project->snapToOutFrame(m_timeStart, false, m_prefs.fps(), nullptr);
    return Project_sV::outputTimes(start, m_timeEnd, m_prefs.fps()).size();
}

void RenderTask_sV::setResume(int frames)
{
    m_resumeFrames = qMax(0, frames);
    if (auto *video = dynamic_cast<exportVideoRenderTarget *>(m_renderTarget)) {
        video->setResume(m_resumeFrames);
    }
}

QSize RenderTask_sV::resolution()
{
    const cv::Mat frame = const_cast<Project_sV*>(m_project)->frameSource()->frameMat(0, m_prefs.size);
    return QSize(frame.cols, frame.rows);
}

#pragma mark - 
#pragma mark rendering

/**
 *  this is the real workhorse.
 * maybe we should not call this directly, but instead from doWork ?
 */
namespace {
/// One output frame for a worker
struct RenderJob {
    int index = 0;
    Project_sV::FramePlan plan;
};
/// A worker's result
struct RenderResult {
    cv::Mat image;      ///< CV_16UC3
    QString error;      ///< Not empty if rendering failed
    bool skipped = false; ///< The target has the frame already (#47)
};
}

void RenderTask_sV::slotContinueRendering()
{
    qDebug()<<"Starting rendering process in Thread "<<thread()->currentThreadId();

    m_stopwatch.start();
    m_project->maintainCache(); // make room before rendering adds to the cache

    // Output times, as the frames were rendered one after the other before 6b
    int framesBefore;
    m_nextFrameTime = m_project->snapToOutFrame(m_timeStart, false, m_prefs.fps(), &framesBefore);
    qDebug() << "Frame snapping in from " << m_timeStart << " to " << m_nextFrameTime;
    Q_ASSERT(int((m_nextFrameTime - m_project->nodes()->startTime()) * m_prefs.fps().fps() + .5) == framesBefore);
    const QList<qreal> times = Project_sV::outputTimes(m_nextFrameTime, m_timeEnd, m_prefs.fps());
    const int framesTotal = times.size();
    setupProgress(tr("Rendering Slow-Mo …"), qMax(1, framesTotal));
    auto outputFrame = [&](int index) {
        return int((times.at(index) - m_project->nodes()->startTime()) * m_prefs.fps().fps() + .5);
    };

    // Set when rendering fails; the task then ends with signalRenderingAborted.
    QString failure;
    bool stoppedByUser = false;

    try {
        m_renderTarget->openRenderTarget();
    } catch (Error_sV &err) {
        failure = err.message();
    }

    const int workerCount = m_prefs.threads > 0 ? m_prefs.threads : qMax(1, QThread::idealThreadCount());
    // Frames planned ahead of the next frame to write; bounds the memory of finished frames
    const int window = 2 * workerCount + 2;
    qDebug() << "Rendering with" << workerCount << "workers";

    // OpenCV keeps its own thread pool (TBB) for DIS and remap. Limiting it to one thread while the
    // workers run made no difference (DIS: about 26 flows/s with 16 callers either way, on 8 cores
    // with SMT), and it helps a single worker and the last frames of a render.

    // Workers stop computing optical flow as soon as the render is stopped
    RenderPreferences_sV workerPrefs = m_prefs;
    workerPrefs.stop = &m_stopRendering;

    WorkQueue_sV<RenderJob> queue;
    ReorderBuffer_sV<RenderResult> results;
    std::vector<std::thread> workers;
    if (failure.isEmpty()) {
        for (int w = 0; w < workerCount; w++) {
            workers.emplace_back([&]() {
                RenderJob job;
                while (queue.pop(job)) {
                    RenderResult result;
                    try {
                        result.image = m_project->renderFrame(job.plan, workerPrefs);
                    } catch (Error_sV &err) {
                        // Includes FlowBuildingError and InterpolationError
                        result.error = err.message();
                    } catch (std::exception &err) {
                        result.error = QString::fromLocal8Bit(err.what());
                    }
                    results.put(job.index, std::move(result));
                }
            });
        }
    }

    // A resumed video render starts after the frames kept from the earlier render (B15)
    const int resumeFrames = qMin(m_resumeFrames, framesTotal);
    int planned = resumeFrames;
    qint64 msPlanning = 0, msWaiting = 0, msWriting = 0; // time of this thread, for the log
    int framesDone = resumeFrames;
    results.startAt(resumeFrames);
    if (resumeFrames > 0) {
        updateMessage(tr("Continuing after frame %1 of %2").arg(resumeFrames).arg(framesTotal));
        updateProgress(resumeFrames);
    }
    int framesSkipped = 0;
    qint64 renderStart = -1; // Time of the first rendered frame, for the rate
    while (failure.isEmpty() && framesDone < framesTotal) {
        if (m_stopRendering) {
            qDebug()<<"Aborting Rendering process in Thread "<<thread()->currentThreadId();
            stoppedByUser = true;
            break;
        }

        // Plan ahead: shutter functions in this thread, source frames decoded in order into the cache
        const qint64 planStart = m_stopwatch.elapsed();
        while (planned < framesTotal && planned < framesDone + window && !m_stopRendering) {
            RenderJob job;
            job.index = planned;
            try {
                if (m_renderTarget->skipFrame(outputFrame(planned))) {
                    RenderResult skipped;
                    skipped.skipped = true;
                    results.put(planned, skipped);
                } else {
                    job.plan = m_project->planFrame(times.at(planned), m_prefs);
                    for (int f : job.plan.sourceFrames(int(m_project->frameSource()->framesCount()))) {
                        m_project->frameSource()->frameMat(f, m_prefs.size);
                    }
                    queue.push(job);
                }
            } catch (Error_sV &err) {
                RenderResult failed;
                failed.error = err.message();
                results.put(planned, failed);
            }
            planned++;
        }
        msPlanning += m_stopwatch.elapsed() - planStart;

        RenderResult result;
        const qint64 waitStart = m_stopwatch.elapsed();
        const bool got = results.takeNext(result, 100);
        msWaiting += m_stopwatch.elapsed() - waitStart;
        if (!got) {
            continue; // check for stop again
        }
        if (!result.error.isEmpty()) {
            failure = result.error;
            break;
        }
        const int index = framesDone;
        if (result.skipped) {
            framesSkipped++;
        } else {
            if (renderStart < 0) {
                renderStart = m_stopwatch.elapsed();
            }
            const qint64 writeStart = m_stopwatch.elapsed();
            m_renderTarget->slotConsumeFrame(result.image, outputFrame(index));
            msWriting += m_stopwatch.elapsed() - writeStart;
        }
        framesDone++;

        // Rate and remaining time, from the frames rendered in this run
        QString remaining;
        const int framesRendered = framesDone - framesSkipped - resumeFrames;
        if (framesRendered > 0) {
            const double msPerFrame = double(qMax(qint64(1), m_stopwatch.elapsed() - renderStart)) / framesRendered;
            remaining = tr("%1 frames/s, about %2 remaining.")
                    .arg(1000 / msPerFrame, 0, 'f', 2)
                    .arg(QTime(0,0).addMSecs(qint64(msPerFrame * qMax(0, framesTotal - framesDone))).toString("hh:mm:ss"));
        }
        if (framesSkipped > 0) {
            remaining = tr("%1 existing frames skipped. ").arg(framesSkipped) + remaining;
        }
        const qreal srcTime = m_project->nodes()->sourceTime(times.at(index));
        updateMessage(tr("Rendered frame %1 of %2 @ %3 s from input position %4 s (frame %5)\n%6")
                      .arg(QString::number(framesDone), QString::number(framesTotal),
                           QString::number(times.at(index), 'f', 2),
                           QString::number(srcTime, 'f', 2),
                           QString::number(srcTime*m_project->frameSource()->fps()->fps(), 'f', 2),
                           remaining));
        updateProgress(framesDone);

        if (framesDone % 100 == 0) {
            m_project->maintainCache();
            const Cache_sV::Stats cache = Cache_sV::instance().stats();
            qDebug() << "Memory cache:" << cache.bytes / (1024 * 1024) << "of" << cache.budget / (1024 * 1024)
                     << "MiB," << cache.entries << "entries," << cache.hits << "hits," << cache.misses
                     << "misses," << cache.evictions << "evictions";
        }
    }

    qDebug() << "Render thread: planning (decoding)" << msPlanning << "ms, waiting for workers" << msWaiting
             << "ms, writing" << msWriting << "ms";

    // Workers end their current frame; after a stop that happens before more optical flow is computed
    queue.close();
    for (std::thread &worker : workers) {
        worker.join();
    }

    // Also after a stop or a failure, so that a video ends as a regular file with the frames so far
    try {
        m_renderTarget->closeRenderTarget();
    } catch (Error_sV &err) {
        if (failure.isEmpty()) {
            failure = err.message();
        } else {
            qWarning() << "Finishing the output after the failure:" << err.message();
        }
    }

    m_project->maintainCache();
    m_renderTimeElapsed = m_stopwatch.elapsed();
    const QString timeTaken = QTime(0,0).addMSecs(m_renderTimeElapsed).toString("hh:mm:ss");
    qDebug() << "Rendering ended after " << timeTaken;
    qDebug()<<"Rendering process finished in Thread "<<thread()->currentThreadId();

    // The process can't be stopped anymore.
    _working = false;

    // Exactly one of these signals ends the task.
    if (!failure.isEmpty()) {
        qDebug() << "Rendering failed: " << failure;
        emit signalRenderingAborted(tr("Rendering failed.") + "\n\n" + failure);
    } else if (stoppedByUser) {
        emit signalRenderingStopped(timeTaken);
    } else {
        emit signalRenderingFinished(timeTaken);
    }
}
