/*
This file is part of slowmoVideo.
Copyright (C) 2012  Lucas Walter
              2012  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/
#include "flowSourceOpenCV_sV.h"
#include "project_sV.h"
#include "abstractFrameSource_sV.h"
#include "flowRW_sV.h"
#include "flowField_sV.h"

#include <QtCore/QElapsedTimer>

#include <opencv2/imgcodecs.hpp>
#include <opencv2/video/tracking.hpp>

FlowSourceOpenCV_sV::FlowSourceOpenCV_sV(Project_sV *project) :
    AbstractFlowSource_sV(project)
{
    createDirectories();
}

namespace {
void saveFlow(const cv::Mat &flow, const std::string &filename)
{
    FlowField_sV flowField(flow.cols, flow.rows);
    for (int y = 0; y < flow.rows; y++) {
        for (int x = 0; x < flow.cols; x++) {
            const cv::Point2f &f = flow.at<cv::Point2f>(y, x);
            flowField.setX(x, y, f.x);
            flowField.setY(x, y, f.y);
        }
    }
    FlowRW_sV::save(filename, &flowField);
}
}

/**
 *  Path of the flow file. The "dis-" prefix keeps flow from the removed algorithms
 *  (files starting with "ocv-") from being used.
 */
const QString FlowSourceOpenCV_sV::flowPath(const uint leftFrame, const uint rightFrame, const FrameSize frameSize) const
{
    const QDir dir = (frameSize == FrameSize_Orig) ? m_dirFlowOrig : m_dirFlowSmall;
    const QString direction = (leftFrame < rightFrame) ? "forward" : "backward";
    return dir.absoluteFilePath(QString("dis-%1-%2-%3.sVflow").arg(direction).arg(leftFrame).arg(rightFrame));
}

FlowField_sV* FlowSourceOpenCV_sV::buildFlow(uint leftFrame, uint rightFrame, FrameSize frameSize) noexcept(false)
{
    const QString flowFileName(flowPath(leftFrame, rightFrame, frameSize));

    /// \todo Check if size is equal
    if (!QFile(flowFileName).exists()) {
        QElapsedTimer time;
        time.start();
        const QString prevpath = project()->frameSource()->framePath(leftFrame, frameSize);
        const QString path = project()->frameSource()->framePath(rightFrame, frameSize);

        const cv::Mat prevgray = cv::imread(prevpath.toStdString(), cv::IMREAD_GRAYSCALE);
        if (prevgray.empty()) {
            throw FlowBuildingError(QObject::tr("Could not read image %1").arg(prevpath));
        }
        const cv::Mat gray = cv::imread(path.toStdString(), cv::IMREAD_GRAYSCALE);
        if (gray.empty()) {
            throw FlowBuildingError(QObject::tr("Could not read image %1").arg(path));
        }

        // Flow such that prev(x) = next(x + flow(x))
        cv::Mat flow;
        cv::Ptr<cv::DISOpticalFlow> dis = cv::DISOpticalFlow::create(cv::DISOpticalFlow::PRESET_MEDIUM);
        dis->calc(prevgray, gray, flow);
        QDir().mkpath(QFileInfo(flowFileName).absolutePath());
        saveFlow(flow, flowFileName.toStdString());

        qDebug() << "Optical flow built for " << flowFileName << " in " << time.elapsed() << " ms.";
    } else {
        qDebug().nospace() << "Re-using existing flow image for left frame " << leftFrame << " to right frame " << rightFrame << ": " << flowFileName;
    }

    try {
        return FlowRW_sV::load(flowFileName.toStdString());
    } catch (FlowRW_sV::FlowRWError &err) {
        throw FlowBuildingError(err.what());
    }
}
