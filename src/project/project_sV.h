/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef PROJECT_SV_H
#define PROJECT_SV_H

#include "tag_sV.h"
#include "curveEdit_sV.h"
#include "nodeList_sV.h"
#include "renderPreferences_sV.h"
#include "../lib/defs_sV.hpp"


#include <QtCore/QObject>

#include <memory>
#include <QtCore/QFile>
#include <QtCore/QDir>
#include <QtGui/QImage>
#include <opencv2/core.hpp>
#include <QThread>

class ProjectPreferences_sV;
class Flow_sV;
class AbstractFrameSource_sV;
class AbstractFlowSource_sV;
class MotionBlur_sV;
class ShutterFunctionList_sV;
class RenderTask_sV;
class FlowField_sV;
class QSignalMapper;
class QProcess;
class QRegExp;
class QTimer;
class QUndoStack;

/**
  \brief slowmoVideo project holding all important information.
  */
class Project_sV : public QObject
{
    Q_OBJECT

public:
    /**
      Creates an empty project with a new project ID. A frame source can be loaded with
      loadFrameSource(). Cached data goes to the cache location (see CacheLocation_sV).
      */
    Project_sV();
    ~Project_sV();

    ProjectPreferences_sV* preferences() { return m_preferences; }

    /** The project filename should be set when saving or loading the project. */
    void setProjectFilename(QString filename);
    /** \return The filename this project was last saved as. */
    QString projectFilename() const;

    /// UUID of the project; the key of its cache (spec 005, #189). Created with the project.
    QString projectId() const { return m_projectId; }
    /// Used when loading a project file that has an ID.
    void setProjectId(const QString &id);

    /// Keep the project cache next to the project file (<name>.sVcache) instead of the cache root
    bool cacheNextToProject() const { return m_cacheNextToProject; }
    /**
      Changes where the project cache is kept and moves an existing cache there
      (unless \c moveCache is false, as when loading a project file).
      \return false if the cache could not be moved
      */
    bool setCacheNextToProject(bool nextToProject, bool moveCache = true);
    /**
      After loading: if the cache is not where the option says, but at the other place (the option
      was changed and the project not saved), the option follows the cache.
      */
    void locateProjectCache();

    /**
      Project tier of the cache (flow, edited flow).
      The directory is not created.
      */
    QDir projectCacheDir(const QString &subdir = QString()) const;
    /// Source tier of the cache for the current frame source; not created.
    QDir sourceCacheDir(const QString &subdir = QString()) const;
    /**
      Marks this project's and its source's cache folders as used and removes least recently
      used cache data of other projects and sources if the disk budget is exceeded (spec 005, 5b).
      */
    void maintainCache() const;

    /**
      Save As: the project becomes a copy with a new ID and the file name \c newFilename.
      Its project cache is a copy of the old one, so the two projects never share edited data.
      \return false if copying the cache failed
      */
    bool becomeCopy(const QString &newFilename);

    /**
      Folders of slowmoVideo ≤ 0.6 (frames, cache, rendered) in the project folder.
      Folders containing the input files or the render output are not listed.
      */
    QStringList oldCacheFolders() const;
    /// Deletes the folders from oldCacheFolders(). \return false if one could not be deleted
    bool deleteOldCacheFolders();
    /// The user answered the question about old cache folders (stored in the project file)
    bool oldCacheHandled() const { return m_oldCacheHandled; }
    void setOldCacheHandled(bool handled) { m_oldCacheHandled = handled; }

    /** \param frameSource will be managed (deleted) by the project. If \c NULL, an empty frame source will be used. */
    void loadFrameSource(AbstractFrameSource_sV *frameSource);

    AbstractFrameSource_sV* frameSource() { return m_frameSource; }
    AbstractFlowSource_sV* flowSource() { return m_flowSource; }
    NodeList_sV *nodes() const { return m_nodes; }
    QList<Tag_sV> *tags() const { return m_tags; }

    /// Undo history of curve and tag edits (see CurveState_sV)
    QUndoStack *undoStack() const { return m_undoStack; }
    /// Current nodes and tags, for undo
    CurveState_sV curveState() const;
    /// Replaces nodes and tags (undo/redo) and emits curveRestored().
    void restoreCurveState(const CurveState_sV &state);
    /**
      Adds an undo step for an edit that has already been applied, if it changed
      something compared to \c before. Emits curveEdited().
      \return true if a step was added
      */
    bool pushCurveEdit(const QString &text, const CurveState_sV &before);
    /// Sets the snapping grids of the node list from the render and source frame rates.
    void updateSnapGrid();
    ShutterFunctionList_sV* shutterFunctions() { return m_shutterFunctions; }
    MotionBlur_sV *motionBlur() { return m_motionBlur; }

    /** \see replaceRenderTask() */
    RenderTask_sV *renderTask() { return m_renderTask; }
    void replaceRenderTask(RenderTask_sV *task);


    /**
      \fn snapToFrame()
      \brief Snaps in the given time on a grid given by the number of frames per second.
      This allows to, for example, render from 0 to 3.2 seconds and then from 3.2 to 5 seconds
      to images with the same effect as rendering all at once. Always starts from 0!
      \param time Time to snap in
      \param roundUp To chose between rounding up or down
      \param fps Frames per second to use.
      */
    /**
      \fn toOutTime()
      \brief Converts a time expression like \c f:123 or \c :start to an output time \c float.

      Accepted input format:
      \li \c 24.3 or \c t:24.3 for 24.3 seconds
      \li \c f:123 for frame 123
      \li \c p:25% for 25 %
      \li \c l:slowdown for the slowdown label (tag)
      \li \c :start and \c :end for project start/end
      */
    static qreal snapToFrame(const qreal time, bool roundUp, const Fps_sV& fps, int* out_framesBeforeHere);
    qreal snapToOutFrame(qreal time, bool roundUp, const Fps_sV& fps, int* out_framesBeforeHere) const;
    qreal toOutTime(QString timeExpression, const Fps_sV& fps) const noexcept(false);


    /// What renderFrame() needs for one output frame; see planFrame()
    struct FramePlan {
        qreal outTime = 0;
        float sourceFrame = 0;   ///< Source position (frames)
        bool blur = false;       ///< Motion blur from sourceFrame to blurEnd
        float blurEnd = 0;
        bool blurFadesOut = false; ///< Trail preset: moments near sourceFrame weigh less (003 B13)
        float replaySpeed = 0;
        /// Source frames the frame is made of (to decode them in order before rendering)
        QList<int> sourceFrames(int framesCount) const;
    };
    /**
      Source position and motion blur of the output frame at \c outTime. Evaluates the shutter
      function (JavaScript), so it must be called from one thread at a time (spec 006, 6b).
      \throws Error_sV if \c outTime is outside the curve
      */
    FramePlan planFrame(qreal outTime, const RenderPreferences_sV &prefs) const noexcept(false);
    /**
      Source position (frames) of the output frame at \c outTime, as in planFrame(), without the
      shutter function; safe to call while rendering (timeline preview, spec 003 B14).
      \c outTime is clamped to the curve.
      */
    float sourceFrameAt(qreal outTime) const;
    /// Output times of the frames from \c snappedStart (see snapToOutFrame()) to before \c end
    static QList<qreal> outputTimes(qreal snappedStart, qreal end, const Fps_sV &fps);
    /// Renders a planned frame as \c CV_16UC3 (BGR); thread-safe
    cv::Mat renderFrame(const FramePlan &plan, const RenderPreferences_sV &prefs) noexcept(false);
    /// planFrame() and renderFrame(), rounded to 8 bit (render preview)
    QImage render(qreal outTime, RenderPreferences_sV prefs);

    std::shared_ptr<const FlowField_sV> requestFlow(int leftFrame, int rightFrame, const FrameSize frameSize) noexcept(false);

    /// Logs the message and emits signalWarning (thread-safe; e.g. a damaged edited flow file)
    void reportWarning(const QString &message);

    /**
      \brief Searches for objects near the given \c pos.
      This search includes tags.
      \see NodeList_sV::objectsNear() Used by this method. Does not include tags.
      */
    QList<NodeList_sV::PointerWithDistance> objectsNear(QPointF pos, qreal tmaxdist) const;


signals:
    /// Nodes and tags were replaced by undo or redo; pointers to nodes and tags are invalid.
    void curveRestored();
    /// An edit of nodes or tags was recorded with pushCurveEdit().
    void curveEdited();
    /// Something the user should know, e.g. that an edited flow file is damaged (may be emitted from the render thread)
    void signalWarning(const QString &message);

public:
    /// Reload the flow source in case the user changed the default (preferred) method.
    void reloadFlowSource();
    /// Tells flow source and motion blur that the project cache moved.
    void updateCacheDirs();


private:
    QString m_projectFilename;
    QString m_projectId;
    bool m_cacheNextToProject;
    bool m_oldCacheHandled;

    ProjectPreferences_sV *m_preferences;

    AbstractFrameSource_sV *m_frameSource;
    AbstractFlowSource_sV *m_flowSource;
    MotionBlur_sV *m_motionBlur;

    NodeList_sV *m_nodes;
    QList<Tag_sV> *m_tags;
    QUndoStack *m_undoStack;
    //TODO: remove this
    RenderTask_sV *m_renderTask;
    ShutterFunctionList_sV *m_shutterFunctions;

    qreal sourceTimeToFrame(qreal time) const;
    float clampedSourceTime(qreal outTime) const;

    void init();

};

#endif // PROJECT_SV_H
