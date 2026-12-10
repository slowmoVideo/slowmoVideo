/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include <algorithm>
#include "project_sV.h"
#include "projectPreferences_sV.h"
#include "emptyFrameSource_sV.h"
#include "flowSourceOpenCV_sV.h"
#include "interpolator_sV.h"
#include "motionBlur_sV.h"
#include "nodeList_sV.h"
#include "renderTask_sV.h"
#include "shutterFunction_sV.h"
#include "shutterFunctionList_sV.h"
#include "flowRW_sV.h"
#include "flowField_sV.h"
#include "cacheLocation_sV.h"
#include "diskCache_sV.h"
#include "videoFrameSource_sV.h"
#include "imagesFrameSource_sV.h"
#include "../media/mediaSource_sV.h"


#include <cmath>

#include <QFile>
#include <QUndoStack>
#include <QSettings>
#include <QThread>

#include <QFileInfo>
#include <QUuid>

//#define DEBUG_P
#ifdef DEBUG_P
#include <iostream>
#endif


#define MIN_FRAME_DIST .001

Project_sV::Project_sV()
{
    init();
}

void Project_sV::init()
{
    m_projectId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_cacheNextToProject = false;
    m_oldCacheHandled = false;
    m_preferences = new ProjectPreferences_sV();
    m_frameSource = new EmptyFrameSource_sV(this);
    m_flowSource = 0;
    m_motionBlur = new MotionBlur_sV(this);
    reloadFlowSource();
    m_tags = new QList<Tag_sV>();
    m_nodes = new NodeList_sV();
    m_undoStack = new QUndoStack(this);
    m_shutterFunctions = new ShutterFunctionList_sV(m_nodes);
    m_renderTask = nullptr;

}

Project_sV::~Project_sV()
{
    delete m_renderTask;
    delete m_preferences;
    delete m_frameSource;
    delete m_flowSource;
    delete m_motionBlur;
    delete m_tags;
    delete m_nodes;
    delete m_shutterFunctions;
}

CurveState_sV Project_sV::curveState() const
{
    // Deep copies: an implicitly shared copy would make the live lists detach on the next
    // edit, and pointers to nodes or tags taken before (e.g. the node being dragged) would
    // then point into the snapshot instead of the project.
    CurveState_sV state;
    state.nodes.reserve(m_nodes->size());
    for (const Node_sV &node : m_nodes->nodes()) {
        state.nodes.append(node);
        state.nodes.last().select(node.selected()); // not copied by Node_sV
    }
    state.tags.reserve(m_tags->size());
    for (const Tag_sV &tag : *m_tags) {
        state.tags.append(tag);
    }
    return state;
}

void Project_sV::restoreCurveState(const CurveState_sV &state)
{
    m_nodes->setNodes(state.nodes);
    *m_tags = state.tags;
    emit curveRestored();
}

bool Project_sV::pushCurveEdit(const QString &text, const CurveState_sV &before)
{
    CurveState_sV after = curveState();
    if (after.sameAs(before)) {
        return false;
    }
    m_undoStack->push(new CurveEditCommand_sV(this, text, before, after));
    emit curveEdited();
    return true;
}

void Project_sV::updateSnapGrid()
{
    const Fps_sV *sourceFps = m_frameSource != nullptr ? m_frameSource->fps() : nullptr;
    m_nodes->setSnapFps(m_preferences->renderFPS().fps(),
                        sourceFps != nullptr ? sourceFps->fps() : 0);
}

void Project_sV::reloadFlowSource()
{
    delete m_flowSource;
    m_flowSource = new FlowSourceOpenCV_sV(this);
}

void Project_sV::updateCacheDirs()
{
    m_flowSource->slotUpdateProjectDir();
}

void Project_sV::setProjectFilename(QString filename)
{
    m_projectFilename = filename.isEmpty() ? filename : QFileInfo(filename).absoluteFilePath();
    if (m_cacheNextToProject) {
        updateCacheDirs();
    }
}

void Project_sV::setProjectId(const QString &id)
{
    if (id.isEmpty() || id == m_projectId) {
        return;
    }
    m_projectId = id;
    updateCacheDirs();
}

bool Project_sV::setCacheNextToProject(bool nextToProject, bool moveCache)
{
    if (nextToProject == m_cacheNextToProject) {
        return true;
    }
    const QDir oldDir = projectCacheDir();
    m_cacheNextToProject = nextToProject;
    const QDir newDir = projectCacheDir();
    bool ok = true;
    if (moveCache && oldDir.exists() && oldDir.absolutePath() != newDir.absolutePath()) {
        ok = CacheLocation_sV::moveRecursively(oldDir.absolutePath(), newDir.absolutePath());
        if (!ok) {
            qWarning() << "Could not move the project cache from" << oldDir.absolutePath()
                       << "to" << newDir.absolutePath();
        }
    }
    updateCacheDirs();
    return ok;
}

void Project_sV::locateProjectCache()
{
    const QDir configured = projectCacheDir();
    const QDir other = CacheLocation_sV::projectDir(m_projectId, m_projectFilename, !m_cacheNextToProject);
    if (!configured.exists() && other.exists() && configured.absolutePath() != other.absolutePath()) {
        qDebug() << "Project cache found at" << other.absolutePath() << "instead of" << configured.absolutePath();
        m_cacheNextToProject = !m_cacheNextToProject;
        updateCacheDirs();
    }
}

QDir Project_sV::projectCacheDir(const QString &subdir) const
{
    return CacheLocation_sV::projectDir(m_projectId, m_projectFilename, m_cacheNextToProject, subdir);
}

QDir Project_sV::sourceCacheDir(const QString &subdir) const
{
    return CacheLocation_sV::sourceDir(m_frameSource->fingerprint(), subdir);
}

void Project_sV::maintainCache() const
{
    const QString fingerprint = m_frameSource != nullptr ? m_frameSource->fingerprint() : QString();
    DiskCache_sV::touch(projectCacheDir());
    if (!fingerprint.isEmpty()) {
        DiskCache_sV::touch(sourceCacheDir());
    }
    DiskCache_sV::enforceBudget(m_projectId, fingerprint);
}

bool Project_sV::becomeCopy(const QString &newFilename)
{
    const QDir oldDir = projectCacheDir();
    m_projectFilename = QFileInfo(newFilename).absoluteFilePath();
    m_projectId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QDir newDir = projectCacheDir();
    bool ok = true;
    if (oldDir.exists()) {
        ok = CacheLocation_sV::copyRecursively(oldDir.absolutePath(), newDir.absolutePath());
        if (!ok) {
            qWarning() << "Could not copy the project cache from" << oldDir.absolutePath()
                       << "to" << newDir.absolutePath();
        }
    }
    updateCacheDirs();
    return ok;
}

namespace {
/// True if \c path is \c folder or inside it
bool isInside(const QString &path, const QString &folder)
{
    if (path.isEmpty()) {
        return false;
    }
    const QString p = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
    return p == folder || p.startsWith(folder + "/");
}
}

QStringList Project_sV::oldCacheFolders() const
{
    QStringList folders;
    if (m_projectFilename.isEmpty()) {
        return folders;
    }
    const QDir projectFolder = QFileInfo(m_projectFilename).absoluteDir();

    // Files the user cares about; a folder holding one of them is not an old cache
    QStringList keep;
    if (const VideoFrameSource_sV *video = dynamic_cast<const VideoFrameSource_sV*>(m_frameSource)) {
        keep << video->videoFile();
    } else if (const ImagesFrameSource_sV *images = dynamic_cast<const ImagesFrameSource_sV*>(m_frameSource)) {
        keep << images->inputFiles();
    }
    keep << m_preferences->videoFilename() << m_preferences->imagesOutputDir();
    keep << projectCacheDir().absolutePath();

    for (const QString &name : CacheLocation_sV::oldCacheFolderNames()) {
        const QString folder = QDir::cleanPath(projectFolder.absoluteFilePath(name));
        if (!QFileInfo(folder).isDir() || QFileInfo(folder).isSymLink()) {
            continue;
        }
        bool used = false;
        for (const QString &file : keep) {
            used |= isInside(file, folder);
        }
        if (!used) {
            folders << folder;
        }
    }
    return folders;
}

bool Project_sV::deleteOldCacheFolders()
{
    bool ok = true;
    for (const QString &folder : oldCacheFolders()) {
        ok &= QDir(folder).removeRecursively();
    }
    return ok;
}

QString Project_sV::projectFilename() const {
    return m_projectFilename;
}

void Project_sV::loadFrameSource(AbstractFrameSource_sV *frameSource)
{
    if (m_frameSource != nullptr) {
        delete m_frameSource;
    }
    if (frameSource == nullptr) {
        m_frameSource = new EmptyFrameSource_sV(this);
    } else {
        m_frameSource = frameSource;
    }
    m_nodes->setMaxY(m_frameSource->maxTime());
}


//TODO: remove this
void Project_sV::replaceRenderTask(RenderTask_sV *task)
{
    /*
    if (m_renderTask != nullptr) {
        m_renderTask->slotStopRendering();
        m_renderTask->deleteLater();
        m_renderTask = nullptr;
    }
     */
    m_renderTask = task;
}


float Project_sV::clampedSourceTime(qreal outTime) const
{
    float sourceTime = m_nodes->sourceTime(outTime);
    if (sourceTime < 0) {
        sourceTime = 0;
    }
    if (sourceTime > m_frameSource->maxTime()) {
        sourceTime = m_frameSource->maxTime();
    }
    return sourceTime;
}

float Project_sV::sourceFrameAt(qreal outTime) const
{
    if (m_nodes->size() < 2) {
        return 0;
    }
    outTime = qBound(m_nodes->startTime(), outTime, m_nodes->endTime());
    return sourceTimeToFrame(clampedSourceTime(outTime));
}

QList<qreal> Project_sV::outputTimes(qreal snappedStart, qreal end, const Fps_sV &fps)
{
    // As the frames were rendered one after the other before 6b
    QList<qreal> times;
    for (qreal t = snappedStart; t < end; t += 1/fps.fps()) {
        times << t;
    }
    return times;
}

Project_sV::FramePlan Project_sV::planFrame(qreal outTime, const RenderPreferences_sV &prefs) const noexcept(false)
{
    if (outTime < m_nodes->startTime() || outTime > m_nodes->endTime()) {
#ifdef DEBUG_P
        std::cout.precision(30);
        std::cout << m_nodes->startTime() << " -- " << outTime << " -- " << m_nodes->endTime() << std::endl;
        std::cout.flush();
#endif
        throw Error_sV(tr("Output time %1 s is outside of the curve (%2 s to %3 s).")
                       .arg(outTime).arg(m_nodes->startTime()).arg(m_nodes->endTime()));
    }

    const float sourceTime = clampedSourceTime(outTime);
    const float sourceFrame = sourceTimeToFrame(sourceTime);
    FramePlan plan;
    plan.outTime = outTime;
    plan.sourceFrame = sourceFrame;

    int leftIndex = m_nodes->find(outTime);
    if (leftIndex < 0 || m_nodes->size() < 2) {
        throw Error_sV(tr("Cannot render output time %1 s: the curve needs at least two nodes.").arg(outTime));
    }
    if (leftIndex == m_nodes->size()-1) {
        // outTime is at the very end of the node.
        // Take next to last node to still have a right node.
        leftIndex--;
    }

    const Node_sV *leftNode = &(*m_nodes)[leftIndex];
    const Node_sV *rightNode = &(*m_nodes)[leftIndex+1];

    ShutterFunction_sV *shutterFunction = m_shutterFunctions->function(leftNode->shutterFunctionID());

    if (shutterFunction != nullptr) {
        float dy;
        if (outTime+1/prefs.fps().fps() <= m_nodes->endTime()) {
            dy = m_nodes->sourceTime(outTime+1/prefs.fps().fps()) - sourceTime;
        } else {
            dy = sourceTime - m_nodes->sourceTime(outTime-1/prefs.fps().fps());
        }
        float replaySpeed = fabs(dy)*prefs.fps().fps();
        float shutter = shutterFunction->evaluate(
                    (outTime-leftNode->x())/(rightNode->x()-leftNode->x()), // x on [0,1]
                    outTime, // t
                    prefs.fps().fps(), // FPS
                    sourceFrame, // y
                    dy // dy to next frame
                    );
        qDebug() << "Shutter value for output time " << outTime << " is " << shutter;
        if (shutter > 0) {
            plan.blur = true;
            plan.blurEnd = sourceFrame+shutter*prefs.fps().fps();
            plan.blurFadesOut = shutterFunction->fadesOut();
            plan.replaySpeed = replaySpeed;
        }
    }
    return plan;
}

QList<int> Project_sV::FramePlan::sourceFrames(int framesCount) const
{
    const float low = blur ? qMin(sourceFrame, blurEnd) : sourceFrame;
    const float high = blur ? qMax(sourceFrame, blurEnd) : sourceFrame;
    QList<int> frames;
    for (int f = qMax(0, int(std::floor(low))); f <= qMin(framesCount - 1, int(std::ceil(high))); f++) {
        frames << f;
    }
    return frames;
}

cv::Mat Project_sV::renderFrame(const FramePlan &plan, const RenderPreferences_sV &prefs) noexcept(false)
{
    if (plan.blur) {
        try {
            return m_motionBlur->blur(plan.sourceFrame, plan.blurEnd, plan.replaySpeed, prefs, plan.blurFadesOut);
        } catch (RangeTooSmallError_sV &) {}
    }
    return Interpolator_sV::interpolate(this, plan.sourceFrame, prefs);
}

QImage Project_sV::render(qreal outTime, RenderPreferences_sV prefs)
{
    return toQImage(renderFrame(planFrame(outTime, prefs), prefs));
}


std::shared_ptr<const FlowField_sV> Project_sV::requestFlow(int leftFrame, int rightFrame, const FrameSize frameSize) noexcept(false)
{
    if (leftFrame < 0 || rightFrame < 0
            || leftFrame >= m_frameSource->framesCount() || rightFrame >= m_frameSource->framesCount()) {
        throw FlowBuildingError(tr("Cannot build optical flow from frame %1 to %2: the source has %3 frames.")
                                .arg(leftFrame).arg(rightFrame).arg(m_frameSource->framesCount()));
    }
    if (dynamic_cast<EmptyFrameSource_sV*>(m_frameSource) == nullptr) {

        return m_flowSource->buildFlow(leftFrame, rightFrame, frameSize);
    } else {
        throw FlowBuildingError(tr("Empty frame source; Cannot build flow."));
    }
}

void Project_sV::reportWarning(const QString &message)
{
    qWarning().noquote() << message;
    emit signalWarning(message);
}

inline
qreal Project_sV::sourceTimeToFrame(qreal time) const
{
    Q_ASSERT(time >= 0);
    return time * m_frameSource->fps()->fps();
}

qreal Project_sV::snapToFrame(const qreal time, bool roundUp, const Fps_sV &fps, int *out_framesBeforeHere)
{
    Q_ASSERT(time >= 0);
    int frameCount = 0;
    double snapTime = 0;
    double frameLength;
    frameLength = 1.0/fps.fps();

    while (snapTime < time) {
        snapTime += frameLength;
        frameCount++;
    }

    // snapTime is now >= time

    if (!roundUp && snapTime != time) {
        snapTime -= frameLength;
        frameCount--;
    }

    if (out_framesBeforeHere != nullptr) {
        *out_framesBeforeHere = frameCount;
    }

    return snapTime;
}
qreal Project_sV::snapToOutFrame(qreal time, bool roundUp, const Fps_sV &fps, int *out_framesBeforeHere) const
{
    if (time > m_nodes->endTime()) {
        time = m_nodes->endTime();
    }
    time -= m_nodes->startTime();
    if (time < 0) { time = 0; }
    float snapped = snapToFrame(time, roundUp, fps, out_framesBeforeHere) + m_nodes->startTime();
    return snapped;
}
qreal Project_sV::toOutTime(QString timeExpression, const Fps_sV &fps) const noexcept(false)
{
    if (m_nodes->size() < 2) {
        throw Error_sV(tr("Not enough nodes available in the project."));
    }

    // t:time l:label f:frame p:percent :start :end time
    bool ok = false;
    qreal time = 0;
    if (timeExpression.startsWith("t:")) {
        time = timeExpression.mid(2).toDouble(&ok);
        if (!ok) {
            throw Error_sV(tr("%1 is not a valid time. Format: t:123.45").arg(timeExpression));
        }
    } else if (timeExpression.startsWith("l:")) {
        QString label = timeExpression.mid(2);
        bool inputAxisFound = false;
        for (int i = 0; i < m_tags->size(); i++) {
            if (m_tags->at(i).description() == label) {
                if (m_tags->at(i).axis() == TagAxis_Output) {
                    time = m_tags->at(i).time();
                    ok = true;
                    break;
                } else {
                    inputAxisFound = true;
                }
            }
        }
        if (!ok) {
            if (inputAxisFound) {
                throw Error_sV(tr("%1 is an input label and not an output label and cannot be used for rendering.").arg(label));
            } else {
                throw Error_sV(tr("No label found for %1").arg(timeExpression));
            }
        }
    } else if (timeExpression.startsWith("f:")) {
        int frame = timeExpression.mid(2).toInt(&ok);
        if (ok) {
            time = frame / fps.fps();
        } else {
            throw Error_sV(tr("%1 is not a valid frame number. Format: f:1234").arg(timeExpression));
        }
    } else if (timeExpression.startsWith("p:")) {
        QString sPercent = timeExpression.mid(2).trimmed();
        if (sPercent.endsWith("%")) {
            sPercent.chop(1);
        }
        float percent = sPercent.toFloat(&ok);
        if (ok) {
            if (percent >= 0 && percent <= 100) {
                time = m_nodes->startTime() + m_nodes->totalTime()*percent/100;
            } else {
                throw Error_sV(tr("%1 is not a valid percentage number; must be between 0 and 100.").arg(percent));
            }
        } else {
            throw Error_sV(tr("%1 is not a valid percentage expression. Format: p:0% until p:100.0%").arg(timeExpression));
        }
    } else if (timeExpression.startsWith(":")) {
        if (":start" == timeExpression) {
            time = m_nodes->startTime();
        } else if (":end" == timeExpression) {
            time = m_nodes->endTime();
        } else {
            throw Error_sV(tr("%1 is not a valid position. Valid: :start and :end").arg(timeExpression));
        }
    } else {
        time = timeExpression.toDouble(&ok);
        if (!ok) {
            throw Error_sV(tr("Not a valid time format. Options:  t:1.25 or 1.25 (time),  f:1234 (frame),  "
                                   "l:slowdown (label),  p:42.42% (percentage),  :start and :end (project start/end)."));
        }
    }

    time = qMax(time, m_nodes->startTime());
    time = qMin(time, m_nodes->endTime());

    return time;
}

QList<NodeList_sV::PointerWithDistance> Project_sV::objectsNear(QPointF pos, qreal tmaxdist) const
{
    QList<NodeList_sV::PointerWithDistance> list = m_nodes->objectsNear(pos, tmaxdist);

    qreal dist;
    for (int i = 0; i < m_tags->size(); i++) {
        if (m_tags->at(i).axis() == TagAxis_Source) {
            dist = fabs(pos.y() - m_tags->at(i).time());
        } else {
            dist = fabs(pos.x() - m_tags->at(i).time());
        }
        if (dist <= tmaxdist) {
            list << NodeList_sV::PointerWithDistance(&m_tags->at(i), dist, NodeList_sV::PointerWithDistance::Tag);
        }
    }

    std::sort(list.begin(), list.end());

    return list;
}
