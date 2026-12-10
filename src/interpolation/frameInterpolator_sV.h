/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/
#ifndef FRAMEINTERPOLATOR_SV_H
#define FRAMEINTERPOLATOR_SV_H

#include <opencv2/core.hpp>

#include <memory>
#include <stdexcept>
#include <string>

/**
  \brief Frames and optical flow of one source at one frame size, as the interpolators need them.

  Implemented by the host (slowmoVideo: the project, with its frame source and flow cache).
  Errors are reported by throwing; interpolators pass them on unchanged.
  */
class InterpolationInput_sV
{
public:
    virtual ~InterpolationInput_sV() = default;
    /// Number of source frames
    virtual int framesCount() const = 0;
    /// Frame \c n as \c CV_32FC3, BGR, values 0…1
    virtual std::shared_ptr<const cv::Mat> frame(int n) = 0;
    /// Optical flow as \c CV_32FC2 such that <code>from(p) ≈ to(p + flow(p))</code>
    virtual std::shared_ptr<const cv::Mat> flow(int from, int to) = 0;
};

/// Thrown for requests the interpolators cannot answer, e.g. a position outside the source
class InterpolationError_sV : public std::runtime_error
{
public:
    explicit InterpolationError_sV(const std::string &what) : std::runtime_error(what) {}
};

/**
  \brief Computes the frame at a source position, e.g. 14.25 = a quarter of the way from frame 14 to 15.

  Implementations: FlowInterpolator_sV ("Fast"), BlendInterpolator_sV, NearestInterpolator_sV.
  They hold no state between calls and may be used from several threads.
  */
class FrameInterpolator_sV
{
public:
    enum class Mode { Fast, Blend, Nearest };

    virtual ~FrameInterpolator_sV() = default;

    static std::unique_ptr<FrameInterpolator_sV> create(Mode mode);

    /**
      Frame at \c position (0 ≤ position ≤ framesCount − 1) as \c CV_32FC3, BGR, values 0…1.
      A position within 0.001 of a whole frame returns that frame.
      */
    cv::Mat interpolate(InterpolationInput_sV &input, double position) const noexcept(false);

protected:
    /// Frame at \c t (0 < t < 1) between \c left and \c left + 1
    virtual cv::Mat between(InterpolationInput_sV &input, int left, float t) const = 0;
};

/**
  \brief Two-way optical flow: both frames are warped towards position \c t and blended.

  <code>I_t(p) = (1−t)·A(p + t·F_BA(p)) + t·B(p + (1−t)·F_AB(p))</code>, sampled bilinearly with
  \c cv::remap on float images (spec 006, Step 0: the "dis-medium" method of tools/flowcmp).
  */
class FlowInterpolator_sV : public FrameInterpolator_sV
{
protected:
    cv::Mat between(InterpolationInput_sV &input, int left, float t) const override;
public:
    /// \c image sampled at <code>p + s·flow(p)</code>
    static cv::Mat warp(const cv::Mat &image, const cv::Mat &flow, float s);
};

/// Cross-fade of the two neighbouring frames
class BlendInterpolator_sV : public FrameInterpolator_sV
{
protected:
    cv::Mat between(InterpolationInput_sV &input, int left, float t) const override;
};

/// The nearer of the two neighbouring frames
class NearestInterpolator_sV : public FrameInterpolator_sV
{
protected:
    cv::Mat between(InterpolationInput_sV &input, int left, float t) const override;
};

#endif // FRAMEINTERPOLATOR_SV_H
