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
class RenderRecord_sV;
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

    /// Finishes the video file (MP4 and MOV: a regular file with the index at the start). Throws Error_sV.
    void closeRenderTarget() noexcept(false);

    QString targetFile() const { return m_filename; }
    QString vcodec() const { return m_vcodec; }
    QString codecOptions() const { return m_codecOptions; }

    /**
      Continue an earlier render (spec 003 B15): the first \c frames frames of the existing file are
      kept, the new frames go to a part file, and both are joined when the render ends.
      */
    void setResume(int frames) { m_resumeFrames = frames; }
    /**
      True if a render with these settings can be joined to the existing \c file: opens the encoder
      on \c probeFile (a temporary file) and compares the codec parameters.
      */
    bool canAppendTo(const QString &file, const QString &probeFile, QString *why);

public slots:
    void slotConsumeFrame(const cv::Mat &image, const int frameNumber) override;

private:
    QString m_filename;
    QString m_vcodec;
    QString m_codecOptions;
    std::unique_ptr<MediaSink_sV> m_sink;

    int m_resumeFrames = 0;
    QString m_writeFile;   ///< The output, or the part file when resuming
    int m_written = 0;     ///< Frames in the output so far, including the kept ones
    int m_recordInterval = 1;
    std::unique_ptr<RenderRecord_sV> m_record;
    QString partFile() const;
    MediaSink_sV *createSink(const QString &file);
};

#endif // EXPORTVIDEORENDERTARGET_SV_H
