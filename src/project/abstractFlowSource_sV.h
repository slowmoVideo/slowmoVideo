/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef ABSTRACTFLOWSOURCE_SV_H
#define ABSTRACTFLOWSOURCE_SV_H

#include "../lib/defs_sV.hpp"

#include <QtCore>
#include <QDir>

#include <memory>

class Project_sV;
class FlowField_sV;

class AbstractFlowSource_sV
{
public:
    AbstractFlowSource_sV(Project_sV *project);
    virtual ~AbstractFlowSource_sV() {}

    /**
      \return The flow field from \c leftFrame to \c rightFrame: the edited flow if the project
      has one (flowPath()), otherwise the computed flow, which is kept in memory only (spec 005).
      A damaged edited flow file is reported, renamed to *.damaged, and the computed flow is used.
      */
    std::shared_ptr<const FlowField_sV> buildFlow(uint leftFrame, uint rightFrame, FrameSize frameSize) noexcept(false);
    /// Computed flow (memory tier of the cache); ignores edited flow
    virtual std::shared_ptr<const FlowField_sV> computedFlow(uint leftFrame, uint rightFrame, FrameSize frameSize) noexcept(false) = 0;
    /** \return The path of the edited flow file for the given frames (it may not exist) */
    virtual const QString flowPath(const uint leftFrame, const uint rightFrame, const FrameSize frameSize = FrameSize_Orig) const = 0;
    /**
      Writes the computed flow of \c frame → \c frame+1 and back to the edited flow files, unless
      they exist already, so that they can be edited in the flow editor.
      \return The path of the forward flow file
      */
    QString exportForEditing(uint frame, FrameSize frameSize) noexcept(false);

    /// Drops the computed flow of this project's source from memory; edited flow stays.
    void clearFlowCache();
    void createDirectories();
    void cleardirectory(QDir dir);

public slots:
    /**
      \fn slotUpdateProjectDir()
      Informs the flow source that the project directory has changed. If the flow source created sub-directories
      in the old project directories, it can e.g. delete them and create them at the new place.
      */
    virtual void slotUpdateProjectDir() ;

protected:
    Project_sV* project();
    /// Prefix of the computed flow keys in Cache_sV: source fingerprint and algorithm
    QString cacheKeyPrefix() const;

    QDir m_dirFlowSmall;
    QDir m_dirFlowOrig;

private:
    Project_sV *m_project;

};

#endif // ABSTRACTFLOWSOURCE_SV_H
