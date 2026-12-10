/*
This file is part of slowmoVideo.

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef PREVIEWINTERPOLATOR_SV_H
#define PREVIEWINTERPOLATOR_SV_H

#include <QtGui/QImage>
#include <memory>

class AbstractFrameSource_sV;

/**
  \brief Interpolated frames on the preview proxies, for the smooth timeline preview (spec 003 B14)

  Uses the Fast interpolator (spec 006, 6a) on the 480 px proxy frames with DIS optical flow
  (ultrafast preset), computed on demand and kept for the last few frames, so that playing
  forwards computes each flow once. Not thread-safe: use one object per thread.
  */
class PreviewInterpolator_sV
{
public:
    explicit PreviewInterpolator_sV(AbstractFrameSource_sV *source);
    ~PreviewInterpolator_sV();

    /// Proxy frame at the source position (frames); clamped to the source
    QImage frameAt(double position) noexcept(false);
    /// Proxy frame nearest to the source position (no interpolation); clamped to the source
    static QImage nearestFrame(AbstractFrameSource_sV *source, double position);
    /// Index of the frame nearestFrame() shows
    static int nearestIndex(AbstractFrameSource_sV *source, double position);

private:
    class Input;
    std::unique_ptr<Input> m_input;
};

#endif // PREVIEWINTERPOLATOR_SV_H
