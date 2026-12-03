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
#include "cache_sV.h"
#include "flowField_sV.h"

#include <QtCore/QElapsedTimer>

#include <opencv2/imgproc.hpp>
#include <opencv2/video/tracking.hpp>

FlowSourceOpenCV_sV::FlowSourceOpenCV_sV(Project_sV *project) :
    AbstractFlowSource_sV(project)
{
    createDirectories();
}

namespace {
/// Grey image of a frame (QImage RGB32 → 8-bit grey)
cv::Mat grayFrame(Project_sV *project, uint frame, FrameSize frameSize)
{
    const QImage image = project->frameSource()->frameAt(frame, frameSize).convertToFormat(QImage::Format_RGB32);
    if (image.isNull()) {
        throw FlowBuildingError(QObject::tr("Could not read frame %1").arg(frame));
    }
    const cv::Mat bgra(image.height(), image.width(), CV_8UC4, const_cast<uchar *>(image.constBits()),
                       image.bytesPerLine());
    cv::Mat gray;
    cv::cvtColor(bgra, gray, cv::COLOR_BGRA2GRAY);
    return gray;
}

std::shared_ptr<const FlowField_sV> toFlowField(const cv::Mat &flow)
{
    auto flowField = std::make_shared<FlowField_sV>(flow.cols, flow.rows);
    for (int y = 0; y < flow.rows; y++) {
        for (int x = 0; x < flow.cols; x++) {
            const cv::Point2f &f = flow.at<cv::Point2f>(y, x);
            flowField->setX(x, y, f.x);
            flowField->setY(x, y, f.y);
        }
    }
    return flowField;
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

std::shared_ptr<const FlowField_sV> FlowSourceOpenCV_sV::computedFlow(uint leftFrame, uint rightFrame,
                                                                       FrameSize frameSize) noexcept(false)
{
    // Kept in memory only: computing a 1080p flow takes about 80 ms, storing it 8–17 MB (spec 005)
    const QString key = cacheKeyPrefix() + QString("%1-%2:%3:dis-medium")
            .arg(leftFrame).arg(rightFrame).arg(frameSize == FrameSize_Orig ? "o" : "s");
    return Cache_sV::instance().getOrCompute<FlowField_sV>(key, [&]() {
        QElapsedTimer time;
        time.start();
        cv::Mat prevgray, gray;
        try {
            prevgray = grayFrame(project(), leftFrame, frameSize);
            gray = grayFrame(project(), rightFrame, frameSize);
        } catch (FlowBuildingError &) {
            throw;
        } catch (Error_sV &err) {
            throw FlowBuildingError(err.message());
        }

        // Flow such that prev(x) = next(x + flow(x))
        cv::Mat flow;
        cv::Ptr<cv::DISOpticalFlow> dis = cv::DISOpticalFlow::create(cv::DISOpticalFlow::PRESET_MEDIUM);
        dis->calc(prevgray, gray, flow);
        qDebug() << "Optical flow" << leftFrame << "→" << rightFrame << "computed in" << time.elapsed() << "ms";
        return toFlowField(flow);
    }, [](const FlowField_sV &f) { return qint64(f.dataSize()) * qint64(sizeof(float)); });
}
