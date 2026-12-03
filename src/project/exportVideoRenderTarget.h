/*
This file is part of slowmoVideo.
Copyright (C) 2014  Valery Brasseur <vbrasseur@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef EXPORTVIDEORENDERTARGET_SV_H
#define EXPORTVIDEORENDERTARGET_SV_H

#include "abstractRenderTarget_sV.h"

#include <QtCore/QString>

#include <memory>

class MediaSink_sV;
class RenderTask_sV;

/// Encodes the rendered frames to a video file with libavcodec (MediaSink_sV, spec 004).
class exportVideoRenderTarget : public AbstractRenderTarget_sV
{
public:
    /// Constructs a new video render target
    exportVideoRenderTarget(RenderTask_sV *parentRenderTask);
    virtual ~exportVideoRenderTarget();

    /// Creates the output folder and opens the encoder. Throws Error_sV.
    void openRenderTarget() noexcept(false);

    void setTargetFile(const QString& filename);
    /// Codec preset id (MediaSink_sV::presetId) or an encoder name from older projects
    void setVcodec(const QString& codec);
    /// Expert encoder options, "key=value:key=value"
    void setCodecOptions(const QString& options);

    /// Finishes the video file. Throws Error_sV.
    void closeRenderTarget() noexcept(false);

public slots:
    void slotConsumeFrame(const cv::Mat &image, const int frameNumber) override;

private:
    QString m_filename;
    QString m_vcodec;
    QString m_codecOptions;
    std::unique_ptr<MediaSink_sV> m_sink;
};

#endif // EXPORTVIDEORENDERTARGET_SV_H
