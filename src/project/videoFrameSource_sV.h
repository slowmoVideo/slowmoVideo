/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef VIDEOFRAMESOURCE_SV_H
#define VIDEOFRAMESOURCE_SV_H

#include "abstractFrameSource_sV.h"
#include "../lib/defs_sV.hpp"
#include "../media/mediaInfo_sV.h"

#include <memory>

class MediaSource_sV;
class Project_sV;

/**
  \brief Frames from a video file, decoded with libav (spec 004)

  The frame index (timestamp of every frame) is built when the source is opened and kept in
  the source tier of the cache. Original frames are decoded on demand; small frames for
  display come from the proxy video.
 */
class VideoFrameSource_sV : public AbstractFrameSource_sV
{
    Q_OBJECT
public:
    /** Opens the video. Throws FrameSourceError with the reason if it cannot be read. */
    VideoFrameSource_sV(const Project_sV *project, const QString &filename) noexcept(false);
    ~VideoFrameSource_sV();

    int64_t framesCount() const override;
    const Fps_sV* fps() const override;
    QSize frameSize() const override;

    /** \return The absolute path of the input video file. */
    const QString videoFile() const;
    QString fingerprint() const override { return m_fingerprint; }
    /// Properties of the video; frameCount and vfr come from the frame index
    const MediaInfo_sV &mediaInfo() const { return m_info; }

protected:
    cv::Mat readFrame(int64_t frame) noexcept(false) override;
    ProxyBuilder_sV *createProxyBuilder() override;

private:
    QString m_inFile;
    QString m_fingerprint;
    MediaInfo_sV m_info;
    std::shared_ptr<const FrameIndex_sV> m_index;
    std::unique_ptr<MediaSource_sV> m_source;
    Fps_sV m_fps;
};

#endif // VIDEOFRAMESOURCE_SV_H
