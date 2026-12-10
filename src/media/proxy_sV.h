/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef PROXY_SV_H
#define PROXY_SV_H

#include "mediaInfo_sV.h"

#include <QImage>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QThread>
#include <atomic>
#include <list>
#include <map>
#include <memory>
#include <opencv2/core.hpp>

class MediaSource_sV;

/**
  \brief Small proxy video of a source, for display (spec 004, Q3).

  H.264 (all-intra, CRF 17; MJPEG if libx264 is missing), 480 px wide, in Matroska segments
  of segmentLength() frames: a finished segment can be used while the next ones are encoded.
  Every frame is a keyframe, so that any frame decodes with one decode call (spec 007, H2).
  The folder (dirName() in the source tier of the cache) holds seg-00000.mkv, seg-00001.mkv, …
  and the file "complete" when all are done.
  */
namespace Proxy_sV {
    /// Name of the proxy folder; contains the format version, so older proxies are rebuilt
    QString dirName();
    /// Names of proxy folders of older versions, to be removed
    QStringList oldDirNames();
    int segmentLength();
    int width();
    /// Proxy size for a source of the given (displayed) size
    QSize sizeFor(const QSize &source);
    QString segmentPath(const QString &dir, int64_t segment);
    /// Frame index of the segment, written with it, so that opening it needs no scan
    QString indexPath(const QString &dir, int64_t segment);
    bool segmentReady(const QString &dir, int64_t segment);
    bool complete(const QString &dir);
    /// Number of segments for \c frameCount frames
    int64_t segmentCount(int64_t frameCount);
}

/// Encodes proxy frames into segments. Frames are added in order.
class ProxyWriter_sV
{
public:
    /// \param firstFrame must be the start of a segment
    ProxyWriter_sV(const QString &dir, QSize size, int64_t firstFrame = 0);
    ~ProxyWriter_sV();

    /// Adds the next frame (8-bit BGR, proxy size). Throws MediaError_sV.
    void add(const cv::Mat &bgr8) noexcept(false);
    /// Finishes the last segment and marks the proxy complete.
    void finish() noexcept(false);
    /// Encoder in use ("libx264" or "mjpeg")
    QString encoderName() const;

private:
    struct Private;
    std::unique_ptr<Private> d;
    void openSegment();
    void closeSegment();
};

/**
  \brief Builds the proxy in a background thread: one decoding pass of the video
  (or reading the images), continuing after the last finished segment.
  */
class ProxyBuilder_sV : public QThread
{
    Q_OBJECT
public:
    ProxyBuilder_sV(const QString &dir, const QString &videoFile, std::shared_ptr<const FrameIndex_sV> index,
                    QObject *parent = nullptr);
    ProxyBuilder_sV(const QString &dir, const QStringList &images, QObject *parent = nullptr);
    ~ProxyBuilder_sV();

    void stop() { m_stop = true; }
    int64_t total() const { return m_total; }
    int64_t done() const { return m_done; }
    /// Empty if the proxy was built, else the reason
    QString error() const { return m_error; }

protected:
    void run() override;

private:
    QString m_dir;
    QString m_video;
    QStringList m_images;
    std::shared_ptr<const FrameIndex_sV> m_index;
    int64_t m_total;
    std::atomic<int64_t> m_done;
    std::atomic<bool> m_stop;
    QString m_error;
};

/**
  \brief Reads frames from the proxy segments, for random access (seeking with the mouse)

  Keeps the frame index of every segment it has opened and up to openSegments() decoders
  (least recently used are closed). Not thread-safe.
  */
class ProxyReader_sV
{
public:
    explicit ProxyReader_sV(const QString &dir);
    ~ProxyReader_sV();
    /// True if the segment holding \c frame is finished
    bool available(int64_t frame);
    /// Throws MediaError_sV
    QImage image(int64_t frame) noexcept(false);

    static int openSegments() { return 4; }
    /// Number of segment files opened so far (for tests)
    int opens() const { return m_opens; }

private:
    struct Open {
        int64_t segment;
        std::unique_ptr<MediaSource_sV> source;
    };
    QString m_dir;
    std::vector<bool> m_ready;  ///< Segments known to be finished; they never disappear
    std::map<int64_t, std::shared_ptr<const FrameIndex_sV>> m_indexes;
    std::list<Open> m_open;     ///< Most recently used first
    int m_opens = 0;
};

#endif // PROXY_SV_H
