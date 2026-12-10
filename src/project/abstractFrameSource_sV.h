/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef ABSTRACTFRAMESOURCE_SV_H
#define ABSTRACTFRAMESOURCE_SV_H

#include "../lib/defs_sV.hpp"

#include <QImage>
#include <QCache>
#include <QMutex>
#include <QObject>
#include <QSize>

#include <opencv2/core.hpp>
#include <memory>

class Project_sV;
class ProxyBuilder_sV;
class ProxyReader_sV;
class QTimer;

class Div0Exception {};

/**
  \brief Represents a source for input frames, like a video or an image sequence

  Frames are read on demand (spec 004): frameAt() gives frames for rendering, previewFrame()
  gives small frames for display from the proxy video, which initialize() builds in the
  background. frameAt() may be called from the render thread.
  */
class AbstractFrameSource_sV : public QObject
{
    Q_OBJECT
public:
    AbstractFrameSource_sV(const Project_sV *project);
    virtual ~AbstractFrameSource_sV();

    const Project_sV* project() { return m_project; }

    /**
      Starts building the proxy video in the background (if it does not exist yet).
      The source can be used during that time; previewFrame() shows a placeholder for frames
      whose proxy is not ready.
      \see signalNextTask() and the other signals
      */
    virtual void initialize();
    /// \return \c true when the proxy video is complete
    virtual bool initialized() const;
    /// Reason why the proxy could not be built, empty if there is none
    QString proxyError() const { return m_proxyError; }

    /**
      \fn framesCount()
      \return Number of frames in this frame source
      */
    virtual int64_t framesCount() const = 0;
    virtual const Fps_sV* fps() const = 0;
    double maxTime() const noexcept(false);

    /**
      Fingerprint of the source files (CacheLocation_sV::sourceFingerprint()); names the source
      tier of the cache, which projects on the same source share. Empty if there is no source.
      */
    virtual QString fingerprint() const { return QString(); }
    /// Prefix of this source's frame keys in Cache_sV
    QString cacheKeyPrefix() const;

    /// Size of the original frames (as displayed)
    virtual QSize frameSize() const = 0;
    /// Size of the frames for FrameSize_Small (halved until at most 600 px wide)
    QSize smallSize() const;

    /**
      \return The frame at the given position, for rendering: 16-bit BGR (\c CV_16UC3), from the
      memory cache. The pixels are shared with the cache and must not be changed. Throws Error_sV
      if the frame cannot be read; empty if the source is empty. Thread-safe.
      */
    cv::Mat frameMat(const uint frame, const FrameSize frameSize = FrameSize_Orig) noexcept(false);
    /// frameMat() rounded to 8 bit (\c Format_RGB32), e.g. for display and optical flow
    QImage frameAt(const uint frame, const FrameSize frameSize = FrameSize_Orig) noexcept(false);
    /**
      Small frame for display (monitors), from the proxy video. A null image if the proxy
      of this frame is not ready yet (spec 007, H3). Thread-safe; the last previewCacheSize() frames are kept
      in memory. Decodes, so the UI thread uses a PreviewLoader_sV instead (spec 007, H2).
      */
    virtual QImage previewFrame(const uint frame);
    /// True if the proxy of this frame is ready, so previewFrame() returns the frame
    virtual bool previewAvailable(const uint frame);
    static int previewCacheSize() { return 64; }

signals:
    /**
      \fn void signalNextTask(const QString taskDescription, int taskSize)
      A new task has been started, like building the proxy video.
      \param taskSize Number of task items in this task (e.g. number of frames)
      */
    /**
      \fn void signalTaskProgress(int progress)
      The current task has made progress.
      \param progress Task item that has been completed. Should be smaller than taskSize given in signalNextTask().
      */
    /**
      \fn void signalTaskItemDescription(const QString desc)
      \param desc Description for the current task
      */
    /**
      \fn void signalAllTasksFinished()
      All due tasks have been completed.
      */
    void signalNextTask(const QString taskDescription, int taskSize);
    void signalTaskProgress(int progress);
    void signalTaskItemDescription(const QString desc);
    void signalAllTasksFinished();
    /// Progress of building the preview in percent (100 when complete), at least once per second
    void signalPreviewProgress(int percent);
    /// More preview segments are ready: frames that were not ready may be now
    void signalPreviewSegmentsReady();

public slots:
    /// Stops building the proxy video; it continues from the last finished segment next time.
    virtual void slotAbortInitialization();

protected:
    const Project_sV *m_project;

    /// Reads the frame from the source (original size, \c CV_16UC3 BGR); called with the frame mutex locked
    virtual cv::Mat readFrame(int64_t frame) noexcept(false) = 0;
    /// Creates the proxy builder, or nullptr if there is nothing to build
    virtual ProxyBuilder_sV *createProxyBuilder() { return nullptr; }
    /// Folder of the proxy video (source tier of the cache)
    QString proxyDir() const;

private:
    QMutex m_frameMutex;
    QMutex m_previewMutex;
    std::unique_ptr<ProxyReader_sV> m_proxyReader;
    QCache<uint, QImage> m_previewCache;
    ProxyBuilder_sV *m_proxyBuilder;
    QTimer *m_progressTimer;
    int64_t m_readySegments = 0;
    QString m_proxyError;

private slots:
    void slotProxyProgress();
    void slotProxyFinished();
};


#endif // ABSTRACTFRAMESOURCE_SV_H
