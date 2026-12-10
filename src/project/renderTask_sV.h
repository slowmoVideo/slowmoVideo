/*
* 2014 Valery Brasseur <vbrasseur@gmail.com>
*/

#ifndef RENDERTASK_SV_H
#define RENDERTASK_SV_H

#include <QtCore/QObject>
#include <QtCore/QDir>
#include <QtCore/QTime>
#include <QtCore/QElapsedTimer>

#include "renderPreferences_sV.h"

class Project_sV;
class AbstractRenderTarget_sV;



#include <QObject>
#include <QMutex>

#include <atomic>

class RenderTask_sV : public QObject 
{
    Q_OBJECT
    
public:
    RenderTask_sV(Project_sV *project);
    ~RenderTask_sV();

    /**
     * Builds a render task from the render settings stored in the project
     * (target, frame rate, size, interpolation, motion blur, section), as the
     * rendering dialog saves them. Used by the GUI and by `slowmoVideo render`.
     * The optical flow parameters are not part of it.
     * \throws Error_sV if the settings are incomplete or invalid
     */
    static RenderTask_sV *fromProjectPreferences(Project_sV *project) noexcept(false);

    /**
     * Requests the process to start
     *
     * It is thread safe as it uses #mutex to protect access to #_working variable.
     */
    void requestWork();
    /**
     *  Requests the process to abort
     *
     * It is thread safe as it uses #mutex to protect access to #_abort variable.
     */
    void abort();

    void setRenderTarget(AbstractRenderTarget_sV *renderTarget);
    void setTimeRange(qreal start, qreal end);
    void setTimeRange(QString start, QString end);


    qreal timeStart() const { return m_timeStart; }
    qreal timeEnd() const { return m_timeEnd; }
    AbstractRenderTarget_sV *renderTarget() const { return m_renderTarget; }

    /// Rendered frames per second
    Fps_sV fps() { return m_prefs.fps(); }
    /// Output frame resolution
    QSize resolution();

    RenderPreferences_sV& renderPreferences() { return m_prefs; }
    const RenderPreferences_sV& renderPreferences() const { return m_prefs; }
    Project_sV *project() const { return m_project; }
    /// Number of frames of the section
    int framesTotal() const;
    /**
      Continue an earlier video render (spec 003 B15): the first \c frames frames are kept from the
      existing file (see RenderRecord_sV::resumeState()) and the rest is rendered.
      */
    void setResume(int frames);
    int resumeFrames() const { return m_resumeFrames; }
    
    void setupProgress(QString desc, int taskSize);
    void updateProgress(int value);
    void stepProgress(int step=1);
    void updateMessage(QString desc);
    
private:
    /**
     *  true when Worker is doing work
     */
    std::atomic<bool> _working;
    /**
     * Protects access to #_abort
     */
    QMutex mutex;
    
    Project_sV *m_project;
    RenderPreferences_sV m_prefs; ///< \todo Set preferences

    AbstractRenderTarget_sV *m_renderTarget;

    qreal m_timeStart;
    qreal m_timeEnd;
    int m_resumeFrames = 0;

    QElapsedTimer m_stopwatch;
    qint64 m_renderTimeElapsed;

    /// Set by slotStopRendering() from any thread (also a signal handler); the render loop stops
    std::atomic<bool> m_stopRendering;
    qreal m_nextFrameTime;

    qreal m_prevTime;

	int currentProgress;
	
signals:
    /**
     * This signal is emitted when the Worker request to Work
     * requestWork()
     */
    void workFlowRequested();
  
    /**
     *  signal rendering progression
     */
    void signalItemDesc(QString desc);
    void signalTaskProgress(int value);
    
    /**
     * This signal is emitted when process is finished (or being aborted)
     */
    void signalRenderingContinued();
    void signalRenderingStopped(QString renderTime);
    void signalRenderingFinished(QString renderTime);
    void signalRenderingAborted(QString reason);
       
    void signalNewTask(QString desc, int taskSize);
    
public slots:
    /**
      Renders the task: the frames are planned in this thread (shutter functions), rendered by
      renderPreferences().threads workers out of order, and written in order (spec 006, 6b).
      Returns when done; emits exactly one of finished, stopped, aborted.
      */
    void slotContinueRendering();
    /// Stops rendering after the frames in progress. Thread-safe; can be connected directly.
    void slotStopRendering();

};

#endif // RENDERTASK_SV_H

