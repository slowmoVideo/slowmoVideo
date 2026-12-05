/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef MOTIONBLUR_SV_H
#define MOTIONBLUR_SV_H

#include <QtCore/QList>
#include <opencv2/core.hpp>
#include "renderPreferences_sV.h"

class Project_sV;

/// Thrown if the frame range is too small for motion blur to still make sense
class RangeTooSmallError_sV : public Error_sV {
public:
    RangeTooSmallError_sV(QString msg) : Error_sV(msg) {}
};

/**
  \brief Renders motion blur by stacking (averaging) interpolated frames within the shutter time.

  The frames come from the interpolator in float and are not cached on disk (spec 006, 6b).
  Thread-safe once the sample numbers are set.
  */
class MotionBlur_sV
{
public:
    MotionBlur_sV(Project_sV *project);

    /**
      Selects either fastBlur() or slowmoBlur(), depending on the replay speed, or nearest().
      \param replaySpeed Must be >= 0
      */
    cv::Mat blur(float startFrame, float endFrame, float replaySpeed, RenderPreferences_sV prefs,
                 bool fadeOut = false) noexcept(false);
    /**
      Stacks frames at source positions on a grid of 1/8, 1/4, … frames (at most maxSamples()).
      Used when the replay speed is high, where the exact sub-frame positions do not matter.
      \throws RangeTooSmallError_sV if fewer than two positions fall into the range
      */
    cv::Mat fastBlur(float startFrame, float endFrame, const RenderPreferences_sV &prefs, bool fadeOut = false) noexcept(false);
    /// Stacks slowmoSamples() evenly spaced frames, for low replay speeds
    cv::Mat slowmoBlur(float startFrame, float endFrame, const RenderPreferences_sV& prefs, bool fadeOut = false) noexcept(false);
    /// The source frame at \c startFrame, no blur
    cv::Mat nearest(float startFrame, const RenderPreferences_sV& prefs);

    /// Number of samples for slowmoBlur()
    void setSlowmoSamples(int slowmoSamples);
    /// Maximum number of samples for fastBlur()
    void setMaxSamples(int maxSamples);
    int slowmoSamples() const { return m_slowmoSamples; }
    int maxSamples() const { return m_maxSamples; }

private:
    Project_sV *m_project;
    int m_slowmoSamples;
    int m_maxSamples;
    float m_slowmoMaxFrameDist;

    /// Mean of the frames at the given source positions
    /**
      Mean of the interpolated frames at \c positions. With \c fadeOut (trail preset), each frame is
      weighted by ShutterPreset_sV::weight() of its position between \c startFrame (oldest) and \c endFrame.
      */
    cv::Mat stack(const QList<float> &positions, const RenderPreferences_sV &prefs,
                  float startFrame = 0, float endFrame = 0, bool fadeOut = false) noexcept(false);
};

#endif // MOTIONBLUR_SV_H
