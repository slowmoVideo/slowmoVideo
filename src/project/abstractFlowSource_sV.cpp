/*
 This file is part of slowmoVideo.
 Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

 This program is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
 */

#include "abstractFlowSource_sV.h"

#include <QtCore/QMutex>

#include <QDir>

#include "project_sV.h"
#include "abstractFrameSource_sV.h"
#include "cache_sV.h"
#include "flowField_sV.h"
#include "flowRW_sV.h"

AbstractFlowSource_sV::AbstractFlowSource_sV(Project_sV *project) :
    m_project(project)
{
}

Project_sV* AbstractFlowSource_sV::project()
{
    return m_project;
}

/*
 * clear all flow file in flow directories
 */
void AbstractFlowSource_sV::cleardirectory(QDir dir)
{
    dir.setFilter( QDir::NoDotAndDotDot | QDir::Files );
    foreach( QString dirItem, dir.entryList() )
    dir.remove( dirItem );

    dir.setFilter( QDir::NoDotAndDotDot | QDir::Dirs );
    foreach( QString dirItem, dir.entryList() ) {
        QDir subDir( dir.absoluteFilePath( dirItem ) );
        subDir.removeRecursively();
    }
}


QString AbstractFlowSource_sV::cacheKeyPrefix() const
{
    return "flow:" + m_project->frameSource()->fingerprint() + ":";
}

void AbstractFlowSource_sV::clearFlowCache()
{
    Cache_sV::instance().removePrefix(cacheKeyPrefix());
    Cache_sV::instance().removePrefix("editedflow:" + m_project->projectId() + ":");
}

std::shared_ptr<const FlowField_sV> AbstractFlowSource_sV::buildFlow(uint leftFrame, uint rightFrame,
                                                                     FrameSize frameSize) noexcept(false)
{
    const QString file = flowPath(leftFrame, rightFrame, frameSize);
    const QFileInfo info(file);
    if (info.exists()) {
        // Edited flow. The key changes when the flow editor saves the file again.
        const QString key = QString("editedflow:%1:%2:%3:%4").arg(m_project->projectId(), file)
                .arg(info.size()).arg(info.lastModified().toMSecsSinceEpoch());
        try {
            return Cache_sV::instance().getOrCompute<FlowField_sV>(key, [&]() {
                return std::shared_ptr<const FlowField_sV>(FlowRW_sV::load(file.toStdString()));
            }, [](const FlowField_sV &f) { return qint64(f.dataSize()) * qint64(sizeof(float)); });
        } catch (FlowRW_sV::FlowRWError &err) {
            // Render workers may read the same file at once: one of them renames it and warns
            static QMutex damagedMutex;
            QMutexLocker lock(&damagedMutex);
            if (!QFileInfo::exists(file)) {
                return computedFlow(leftFrame, rightFrame, frameSize);
            }
            const QString damaged = file + ".damaged";
            QFile::remove(damaged);
            QFile::rename(file, damaged);
            m_project->reportWarning(QObject::tr("The edited optical flow from frame %1 to %2 cannot be read and is "
                                                 "not used; the computed flow is used instead. The file was renamed "
                                                 "to %3.\n\n%4")
                                     .arg(leftFrame).arg(rightFrame).arg(damaged, QString::fromStdString(err.what())));
        }
    }
    return computedFlow(leftFrame, rightFrame, frameSize);
}

QString AbstractFlowSource_sV::exportForEditing(uint frame, FrameSize frameSize) noexcept(false)
{
    const QList<QPair<uint, uint> > pairs = { qMakePair(frame, frame + 1), qMakePair(frame + 1, frame) };
    for (const auto &pair : pairs) {
        const QString file = flowPath(pair.first, pair.second, frameSize);
        if (QFileInfo::exists(file)) {
            continue;
        }
        std::shared_ptr<const FlowField_sV> flow = computedFlow(pair.first, pair.second, frameSize);
        QDir().mkpath(QFileInfo(file).absolutePath());
        try {
            FlowRW_sV::save(file.toStdString(), const_cast<FlowField_sV *>(flow.get()));
        } catch (FlowRW_sV::FlowRWError &err) {
            throw FlowBuildingError(QString::fromStdString(err.what()));
        }
    }
    return flowPath(frame, frame + 1, frameSize);
}

void AbstractFlowSource_sV::slotUpdateProjectDir()
{
    //TODO: check
    //m_dirFlowSmall.rmdir(".");
    //m_dirFlowOrig.rmdir(".");
    createDirectories();
}


void AbstractFlowSource_sV::createDirectories()
{
    // Not created here; buildFlow() creates them when it writes a flow file.
    m_dirFlowSmall = project()->projectCacheDir("flow/small");
    m_dirFlowOrig = project()->projectCacheDir("flow/orig");
}
