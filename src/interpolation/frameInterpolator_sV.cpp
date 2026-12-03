/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/
#include "frameInterpolator_sV.h"

#include <opencv2/imgproc.hpp>

#include <cmath>

namespace {
/// Positions closer than this to a whole frame are that frame (rounding in the curve)
const double WholeFrameDistance = .001;

std::shared_ptr<const cv::Mat> checkedFrame(InterpolationInput_sV &input, int n)
{
    std::shared_ptr<const cv::Mat> frame = input.frame(n);
    if (!frame || frame->empty() || frame->type() != CV_32FC3) {
        throw InterpolationError_sV("Frame " + std::to_string(n) + " is empty or not a 3-channel float image");
    }
    return frame;
}

std::shared_ptr<const cv::Mat> checkedFlow(InterpolationInput_sV &input, int from, int to, const cv::Size &size)
{
    std::shared_ptr<const cv::Mat> flow = input.flow(from, to);
    if (!flow || flow->type() != CV_32FC2 || flow->size() != size) {
        throw InterpolationError_sV("The optical flow from frame " + std::to_string(from) + " to "
                                    + std::to_string(to) + " is missing or does not match the frame size");
    }
    return flow;
}
}

std::unique_ptr<FrameInterpolator_sV> FrameInterpolator_sV::create(Mode mode)
{
    switch (mode) {
    case Mode::Fast:
        return std::make_unique<FlowInterpolator_sV>();
    case Mode::Blend:
        return std::make_unique<BlendInterpolator_sV>();
    case Mode::Nearest:
        return std::make_unique<NearestInterpolator_sV>();
    }
    throw InterpolationError_sV("Unknown interpolation mode");
}

cv::Mat FrameInterpolator_sV::interpolate(InterpolationInput_sV &input, double position) const noexcept(false)
{
    const int last = input.framesCount() - 1;
    if (!(position >= -WholeFrameDistance && position <= last + WholeFrameDistance)) {
        throw InterpolationError_sV("Source position " + std::to_string(position) + " is outside the source (frames 0 to "
                                    + std::to_string(last) + ")");
    }
    const double nearest = std::round(position);
    if (std::abs(position - nearest) <= WholeFrameDistance) {
        return checkedFrame(input, int(nearest))->clone();
    }
    const int left = int(std::floor(position));
    return between(input, left, float(position - left));
}

cv::Mat FlowInterpolator_sV::warp(const cv::Mat &image, const cv::Mat &flow, float s)
{
    // map(p) = p + s·flow(p)
    cv::Mat map(flow.size(), CV_32FC2);
    cv::parallel_for_(cv::Range(0, flow.rows), [&](const cv::Range &rows) {
        for (int y = rows.start; y < rows.end; y++) {
            const cv::Vec2f *f = flow.ptr<cv::Vec2f>(y);
            cv::Vec2f *m = map.ptr<cv::Vec2f>(y);
            for (int x = 0; x < flow.cols; x++) {
                m[x] = cv::Vec2f(x + s * f[x][0], y + s * f[x][1]);
            }
        }
    });
    cv::Mat out;
    cv::remap(image, out, map, cv::noArray(), cv::INTER_LINEAR, cv::BORDER_REPLICATE);
    return out;
}

cv::Mat FlowInterpolator_sV::between(InterpolationInput_sV &input, int left, float t) const
{
    const std::shared_ptr<const cv::Mat> a = checkedFrame(input, left);
    const std::shared_ptr<const cv::Mat> b = checkedFrame(input, left + 1);
    if (a->size() != b->size()) {
        throw InterpolationError_sV("Frames " + std::to_string(left) + " and " + std::to_string(left + 1)
                                    + " have different sizes");
    }
    const std::shared_ptr<const cv::Mat> forward = checkedFlow(input, left, left + 1, a->size());
    const std::shared_ptr<const cv::Mat> backward = checkedFlow(input, left + 1, left, a->size());

    // A pixel p at time t came from p + t·F_BA(p) in A and goes to p + (1−t)·F_AB(p) in B
    // (the flow at p approximates the flow of the pixel that is at p at time t).
    cv::Mat out;
    cv::addWeighted(warp(*a, *backward, t), 1 - t, warp(*b, *forward, 1 - t), t, 0, out);
    return out;
}

cv::Mat BlendInterpolator_sV::between(InterpolationInput_sV &input, int left, float t) const
{
    const std::shared_ptr<const cv::Mat> a = checkedFrame(input, left);
    const std::shared_ptr<const cv::Mat> b = checkedFrame(input, left + 1);
    cv::Mat out;
    cv::addWeighted(*a, 1 - t, *b, t, 0, out);
    return out;
}

cv::Mat NearestInterpolator_sV::between(InterpolationInput_sV &input, int left, float t) const
{
    return checkedFrame(input, t < .5f ? left : left + 1)->clone();
}
