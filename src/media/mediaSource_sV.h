/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef MEDIASOURCE_SV_H
#define MEDIASOURCE_SV_H

#include "mediaInfo_sV.h"

#include <QImage>
#include <QString>
#include <memory>
#include <opencv2/core.hpp>

struct AVFrame;

/**
  \brief Decodes frames of a video by index (spec 004, R2).

  Frames are addressed through the frame index. A request seeks to the keyframe before the
  frame and decodes up to it; requests that move forward continue decoding without a seek
  as long as no keyframe lies between. Not thread-safe; use one instance per thread.
  */
class MediaSource_sV
{
public:
    /**
      Throws MediaError_sV if the file cannot be opened.
      \param lowLatency For random access in the proxies: no frame threading, so that a frame is
             returned after decoding it, not after one frame per thread; and no probing of the
             stream parameters, which the proxy's header describes (saves 15 ms per file)
      */
    MediaSource_sV(const QString &filename, std::shared_ptr<const FrameIndex_sV> index,
                   bool lowLatency = false) noexcept(false);
    ~MediaSource_sV();
    MediaSource_sV(const MediaSource_sV &) = delete;
    MediaSource_sV &operator=(const MediaSource_sV &) = delete;

    int64_t frameCount() const;
    /// Rotation of the display matrix, applied by frame() and image()
    int rotation() const { return m_rotation; }

    /// Frame \c index with 16 bit per channel, BGR (CV_16UC3), as displayed (rotated)
    cv::Mat frame(int64_t index) noexcept(false);
    /// Frame \c index converted directly to 8 bit (QImage::Format_RGB32), as displayed
    QImage image(int64_t index) noexcept(false);
    /**
      The decoded frame \c index, before conversion; valid until the next call.
      Throws MediaError_sV if the frame cannot be decoded.
      */
    const AVFrame *decode(int64_t index) noexcept(false);

    /// Number of seeks so far (for tests and statistics)
    int seekCount() const { return m_seeks; }

private:
    struct Private;
    std::unique_ptr<Private> d;
    std::shared_ptr<const FrameIndex_sV> m_index;
    QString m_filename;
    int m_rotation = 0;
    int m_seeks = 0;
};

/// 16-bit BGR → 8-bit QImage (Format_RGB32), rounding (v / 257)
QImage toQImage(const cv::Mat &bgr16);
/// QImage → 16-bit BGR (CV_16UC3), v × 257
cv::Mat toMat16(const QImage &image);

#endif // MEDIASOURCE_SV_H
