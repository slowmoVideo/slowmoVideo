/*
 * 2014 Valery Brasseur <vbrasseur@gmail.com>
 */

#include "renderTask_sV.h"
#include "abstractRenderTarget_sV.h"
#include "emptyFrameSource_sV.h"

#include <QCoreApplication>
#include <QImage>
#include <QMetaObject>
#include <QTimer>
#include <QEventLoop>

#include <QThread>
#include <QDebug>
#include "project_sV.h"
#include "nodeList_sV.h"
#include "../lib/defs_sV.hpp"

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
    mutex.lock();
    _working = true;
    m_stopRendering = false;
    qDebug()<<"rendering worker start in Thread "<<thread()->currentThreadId();
    mutex.unlock();
    
    //emit workFlowRequested();

	  qDebug() << "workflow request";
}

/**
 * stop the running thread
 */
void RenderTask_sV::slotStopRendering()
{
	//qDebug()<<"abort rendering required in Thread "<<thread()->currentThreadId();
    mutex.lock();
    if (_working) {
        m_stopRendering = true;
        qDebug()<<"rendering aborting in Thread "<<thread()->currentThreadId();
    }
    mutex.unlock();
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

QSize RenderTask_sV::resolution()
{
    return const_cast<Project_sV*>(m_project)->frameSource()->frameAt(0, m_prefs.size).size();
}

/*
 * return a suitable dir for rendered frame
 */
QDir RenderTask_sV::getRenderDirectory() {
	//bug using : return m_project->getDirectory("cache/rendered");
	QDir dir(m_project->getProjectDir().absolutePath() + "/" + "rendered");
	if (!dir.exists()) {
		dir.mkpath(".");
	}
	return dir;

}

#pragma mark - 
#pragma mark rendering

/**
 *  this is the real workhorse.
 * maybe we should not call this directly, but instead from doWork ?
 */
void RenderTask_sV::slotContinueRendering()
{
    qDebug()<<"Starting rendering process in Thread "<<thread()->currentThreadId();   

    const int framesTotal = qMax(1, int(m_prefs.fps().fps() * (m_timeEnd-m_timeStart) + .5));
    setupProgress(tr("Rendering Slow-Mo …"), framesTotal);
        
    m_stopwatch.start();
    
    m_nextFrameTime=m_timeStart;
    
    int framesBefore;
    qreal snapped = m_project->snapToOutFrame(m_nextFrameTime, false, m_prefs.fps(), &framesBefore);
    qDebug() << "Frame snapping in from " << m_nextFrameTime << " to " << snapped;
    m_nextFrameTime = snapped;
    
    Q_ASSERT(int((m_nextFrameTime - m_project->nodes()->startTime()) * m_prefs.fps().fps() + .5) == framesBefore);

    // Set when rendering fails; the task then ends with signalRenderingAborted.
    QString failure;
    bool stoppedByUser = false;

    try {
    	m_renderTarget->openRenderTarget();
    } catch (Error_sV &err) {
        failure = err.message();
    }
    
    // render loop
    // TODO: add more threading here
    int framesDone = 0;
    int framesSkipped = 0;
    qint64 renderTime = 0; // Time spent on rendered (not skipped) frames, for the rate
    while (failure.isEmpty() && m_nextFrameTime<m_timeEnd) {
    	    QCoreApplication::processEvents();
    	    
        // Checks if the process should be aborted
        mutex.lock();
        bool abort = m_stopRendering;
        mutex.unlock();
        
        if (abort) {
        	// user stop the process
            qDebug()<<"Aborting Rendering process in Thread "<<thread()->currentThreadId();
            stoppedByUser = true;
            break;
        }
        
        // do the work
        int outputFrame = (m_nextFrameTime - m_project->nodes()->startTime()) * m_prefs.fps().fps() + .5;
        qreal srcTime = m_project->nodes()->sourceTime(m_nextFrameTime);
        
        qDebug() << "Rendering frame number " << outputFrame << " @" << m_nextFrameTime << " from source time " << srcTime;

        if (m_renderTarget->skipFrame(outputFrame)) {
            // Image sequence: the frame exists from an earlier run (#47)
            m_nextFrameTime = m_nextFrameTime + 1/m_prefs.fps().fps();
            framesDone++;
            framesSkipped++;
            updateProgress(framesDone);
            continue;
        }

        // Rate and remaining time, from the frames rendered in this run
        QString remaining;
        const int framesRendered = framesDone - framesSkipped;
        if (framesRendered > 0) {
            const double msPerFrame = double(qMax(qint64(1), renderTime)) / framesRendered;
            remaining = tr("%1 frames/s, about %2 remaining.")
                    .arg(1000 / msPerFrame, 0, 'f', 2)
                    .arg(QTime(0,0).addMSecs(qint64(msPerFrame * qMax(0, framesTotal - framesDone))).toString("hh:mm:ss"));
        }
        if (framesSkipped > 0) {
            remaining = tr("%1 existing frames skipped. ").arg(framesSkipped) + remaining;
        }
        updateMessage(tr("Rendering frame %1 of %2 @ %3 s from input position %4 s (frame %5)\n%6")
                            .arg( QString::number(framesDone+1), QString::number(framesTotal),
                                  QString::number(m_nextFrameTime, 'f', 2),
                                  QString::number(srcTime, 'f', 2),
                                  QString::number(srcTime*m_project->frameSource()->fps()->fps(), 'f', 2),
                                  remaining
                             ) );
           
    	 try {
                const qint64 frameStart = m_stopwatch.elapsed();
                QImage rendered = m_project->render(m_nextFrameTime, m_prefs);

                m_renderTarget->slotConsumeFrame(rendered, outputFrame);
                m_nextFrameTime = m_nextFrameTime + 1/m_prefs.fps().fps();
                framesDone++;
                renderTime += m_stopwatch.elapsed() - frameStart;

                updateProgress(framesDone);
                
            } catch (Error_sV &err) {
                // Includes FlowBuildingError and InterpolationError
                failure = err.message();
            }
    } /* while */

    if (failure.isEmpty() && !stoppedByUser) {
        qDebug() << "Rendering : exporting";
        updateMessage(tr("Rendering : exporting"));
        try {
            m_renderTarget->closeRenderTarget();
        } catch (Error_sV &err) {
            failure = err.message();
        }
    }

    m_renderTimeElapsed = m_stopwatch.elapsed();
    const QString timeTaken = QTime(0,0).addMSecs(m_renderTimeElapsed).toString("hh:mm:ss");
    qDebug() << "Rendering ended after " << timeTaken;
    qDebug()<<"Rendering process finished in Thread "<<thread()->currentThreadId();

    // Set _working to false, meaning the process can't be aborted anymore.
    mutex.lock();
    _working = false;
    mutex.unlock();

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
