/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "motionBlur_sV.h"
#include "shutterPreset_sV.h"
#include "project_sV.h"
#include "abstractFrameSource_sV.h"
#include "interpolator_sV.h"


//#define DEBUG

MotionBlur_sV::MotionBlur_sV(Project_sV *project) :
    m_project(project),
    m_slowmoSamples(16),
    m_maxSamples(64),
    m_slowmoMaxFrameDist(.5)
{
}

cv::Mat MotionBlur_sV::blur(float startFrame, float endFrame, float replaySpeed, RenderPreferences_sV prefs,
                            bool fadeOut) noexcept(false)
{
    if (prefs.motionblur == MotionblurType_Nearest) {
        return nearest(startFrame, prefs);
    } else {
        if (replaySpeed > 0.5) {
            return fastBlur(startFrame, endFrame, prefs, fadeOut);
        } else {
            return slowmoBlur(startFrame, endFrame, prefs, fadeOut);
        }
    }
}

cv::Mat MotionBlur_sV::nearest(float startFrame, const RenderPreferences_sV &prefs)
{
    return m_project->frameSource()->frameMat(startFrame, prefs.size);
}

cv::Mat MotionBlur_sV::fastBlur(float startFrame, float endFrame, const RenderPreferences_sV &prefs, bool fadeOut) noexcept(false)
{
    float low, high;
    if (startFrame < endFrame) {
        low = startFrame; high = endFrame;
    } else {
        low = endFrame; high = startFrame;
    }
    low = qMax(low, float(0));
    high = qMin(high, (float)m_project->frameSource()->framesCount()-1);

    float dist = 0.125;
    float lowRounded;
    float highRounded;
    for (; ; dist *= 2) {
        lowRounded = ceil(low/dist)*dist;
        highRounded = floor(high/dist)*dist;
        if ((highRounded-lowRounded)/dist <= m_maxSamples) {
            break;
        }
    }

    QList<float> positions;
    for (float pos = lowRounded; pos < high; pos += dist) {
        positions << pos;
    }
    qDebug() << "Fast blurring " << positions.size() << " frames from " << startFrame << " to " << endFrame << ", low: " << low
             << ", high: " << high << ", with a distance of " << dist;

    if (positions.size() > 1) {
        return stack(positions, prefs, startFrame, endFrame, fadeOut);
    } else {
        throw RangeTooSmallError_sV(QObject::tr("Range too small: Start frame is %1, end frame is %2. "
                                                "Using normal interpolation.").arg(startFrame).arg(endFrame));
    }

}

/// \todo fixed distance as additional option
cv::Mat MotionBlur_sV::slowmoBlur(float startFrame, float endFrame, const RenderPreferences_sV &prefs, bool fadeOut) noexcept(false)
{
    float low, high;
    if (startFrame < endFrame) {
        low = startFrame; high = endFrame;
    } else {
        low = endFrame; high = startFrame;
    }
    low = qMax(low, float(0));
    high = qMin(high, (float)m_project->frameSource()->framesCount()-1); // the last frame, not one after it
    if (high <= low) {
        throw RangeTooSmallError_sV(QObject::tr("Range too small: Start frame is %1, end frame is %2. "
                                                "Using normal interpolation.").arg(startFrame).arg(endFrame));
    }

    float increment = (high-low)/(m_slowmoSamples-1);
    if (increment < .1) {
        qDebug() << "slowmoBlur(): Increasing distance from " << increment << " to .1";
        increment = .1;
    }
    if (increment > m_slowmoMaxFrameDist) {
        qDebug() << "slowmoBlur(): Decreasing distance from " << increment << " to " << m_slowmoMaxFrameDist;
        increment = m_slowmoMaxFrameDist;
    }
    QList<float> positions;
    for (float pos = low; pos <= high; pos += increment) {
        positions << pos;
    }
    return stack(positions, prefs, startFrame, endFrame, fadeOut);
}

cv::Mat MotionBlur_sV::stack(const QList<float> &positions, const RenderPreferences_sV &prefs,
                             float startFrame, float endFrame, bool fadeOut) noexcept(false)
{
    // Mean of the interpolated sub-frames, in float (spec 006, 6b: no motion blur cache on disk)
    cv::Mat sum;
    if (!fadeOut || endFrame == startFrame) {
        for (float pos : positions) {
            const cv::Mat frame = Interpolator_sV::interpolateMat(m_project, pos, prefs.interpolation, prefs.size, prefs.stop);
            if (sum.empty()) {
                sum = frame.clone();
            } else {
                sum += frame;
            }
        }
        return Interpolator_sV::to16(sum / double(positions.size()));
    }
    // Weighted mean (trail preset, spec 003 B13)
    double weights = 0;
    for (float pos : positions) {
        const float w = ShutterPreset_sV::weight(ShutterPreset_sV::Trail, (pos - startFrame) / (endFrame - startFrame));
        const cv::Mat frame = Interpolator_sV::interpolateMat(m_project, pos, prefs.interpolation, prefs.size, prefs.stop);
        if (sum.empty()) {
            sum = frame * w;
        } else {
            sum += frame * w;
        }
        weights += w;
    }
    return Interpolator_sV::to16(sum / weights);
}

void MotionBlur_sV::setSlowmoSamples(int slowmoSamples)
{
    m_slowmoSamples = slowmoSamples;
    Q_ASSERT(m_slowmoSamples > 0);
}

void MotionBlur_sV::setMaxSamples(int maxSamples)
{
    m_maxSamples = maxSamples;
    Q_ASSERT(m_maxSamples > 0);
}
