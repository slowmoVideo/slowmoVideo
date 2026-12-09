/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "abstractFrameSource_sV.h"
#include "cacheLocation_sV.h"
#include "cache_sV.h"
#include "project_sV.h"
#include "../media/mediaSource_sV.h"
#include "../media/proxy_sV.h"

#include <opencv2/imgproc.hpp>

#include <QDir>
#include <QTimer>

AbstractFrameSource_sV::AbstractFrameSource_sV(const Project_sV *project) :
    m_project(project),
    m_proxyBuilder(nullptr),
    m_progressTimer(nullptr)
{
    m_previewCache.setMaxCost(previewCacheSize());
}

AbstractFrameSource_sV::~AbstractFrameSource_sV()
{
    if (m_proxyBuilder != nullptr) {
        m_proxyBuilder->stop();
        m_proxyBuilder->wait();
        delete m_proxyBuilder;
    }
}

double AbstractFrameSource_sV::maxTime() const noexcept(false)
{
    return (framesCount()-1)/fps()->fps();
}

QSize AbstractFrameSource_sV::smallSize() const
{
    QSize size = frameSize();
    while (size.width() > 600) {
        size /= 2;
    }
    return size;
}

QString AbstractFrameSource_sV::proxyDir() const
{
    return CacheLocation_sV::sourceDir(fingerprint(), Proxy_sV::dirName()).absolutePath();
}

QString AbstractFrameSource_sV::cacheKeyPrefix() const
{
    const QString fp = fingerprint();
    return "frame:" + (fp.isEmpty() ? QString::number(quintptr(this), 16) : fp) + ":";
}

QImage AbstractFrameSource_sV::frameAt(const uint frame, const FrameSize size) noexcept(false)
{
    const cv::Mat mat = frameMat(frame, size);
    return mat.empty() ? QImage() : toQImage(mat);
}

cv::Mat AbstractFrameSource_sV::frameMat(const uint frame, const FrameSize size) noexcept(false)
{
    if (frameSize().isEmpty()) {
        return cv::Mat(); // empty source
    }
    if (int64_t(frame) >= framesCount()) {
        throw Error_sV(tr("Frame %1 does not exist; the source has %2 frames.").arg(frame).arg(framesCount()));
    }
    // Memory tier of the cache (spec 005, 5b), shared with other projects on the same source
    const QString key = cacheKeyPrefix() + QString::number(frame) + (size == FrameSize_Small ? ":s" : ":o");
    std::shared_ptr<const cv::Mat> image = Cache_sV::instance().getOrCompute<cv::Mat>(key, [&]() {
        cv::Mat result;
        if (size == FrameSize_Small) {
            const QSize small = smallSize();
            cv::resize(frameMat(frame, FrameSize_Orig), result, cv::Size(small.width(), small.height()), 0, 0,
                       cv::INTER_AREA);
        } else {
            QMutexLocker lock(&m_frameMutex); // decoders are not thread-safe
            result = readFrame(frame);
        }
        if (result.empty()) {
            throw Error_sV(tr("Frame %1 could not be read.").arg(frame));
        }
        CV_Assert(result.type() == CV_16UC3);
        return std::make_shared<const cv::Mat>(result);
    }, [](const cv::Mat &mat) { return qint64(mat.total() * mat.elemSize()); });
    // Shares the pixels with the cache; callers must not write to it
    return *image;
}

bool AbstractFrameSource_sV::previewAvailable(const uint frame)
{
    QMutexLocker lock(&m_previewMutex);
    if (fingerprint().isEmpty()) {
        return false;
    }
    if (!m_proxyReader) {
        m_proxyReader.reset(new ProxyReader_sV(proxyDir()));
    }
    return m_proxyReader->available(frame);
}

QImage AbstractFrameSource_sV::previewFrame(const uint frame)
{
    QMutexLocker lock(&m_previewMutex);
    if (fingerprint().isEmpty()) {
        return QImage();
    }
    if (const QImage *cached = m_previewCache.object(frame)) {
        return *cached;
    }
    if (!m_proxyReader) {
        m_proxyReader.reset(new ProxyReader_sV(proxyDir()));
    }
    if (m_proxyReader->available(frame)) {
        try {
            const QImage image = m_proxyReader->image(frame);
            m_previewCache.insert(frame, new QImage(image));
            return image;
        } catch (Error_sV &err) {
            qWarning() << "Preview of frame" << frame << ":" << err.message();
        }
    }
    return QImage(); // not ready; the monitor says so
}

void AbstractFrameSource_sV::initialize()
{
    if (m_proxyBuilder != nullptr || initialized()) {
        emit signalAllTasksFinished();
        return;
    }
    m_proxyBuilder = createProxyBuilder();
    if (m_proxyBuilder == nullptr) {
        emit signalAllTasksFinished();
        return;
    }
    m_proxyError.clear();
    // Proxies of older formats are not used any more (spec 007, H2)
    for (const QString &old : Proxy_sV::oldDirNames()) {
        QDir oldDir = CacheLocation_sV::sourceDir(fingerprint(), old);
        if (oldDir.exists()) {
            oldDir.removeRecursively();
        }
    }
    connect(m_proxyBuilder, &QThread::finished, this, &AbstractFrameSource_sV::slotProxyFinished);
    m_progressTimer = new QTimer(this);
    connect(m_progressTimer, &QTimer::timeout, this, &AbstractFrameSource_sV::slotProxyProgress);
    emit signalNextTask(tr("Preparing the preview"), int(m_proxyBuilder->total()));
    m_proxyBuilder->start(QThread::LowPriority);
    m_progressTimer->start(250);
}

bool AbstractFrameSource_sV::initialized() const
{
    return !fingerprint().isEmpty() && Proxy_sV::complete(proxyDir());
}

void AbstractFrameSource_sV::slotProxyProgress()
{
    if (m_proxyBuilder != nullptr) {
        const int64_t done = m_proxyBuilder->done();
        const int64_t total = qMax<int64_t>(1, m_proxyBuilder->total());
        emit signalPreviewProgress(int(done * 100 / total));
        const int64_t ready = done / Proxy_sV::segmentLength();
        if (ready != m_readySegments) {
            m_readySegments = ready;
            emit signalPreviewSegmentsReady();
        }
        emit signalTaskProgress(int(m_proxyBuilder->done()));
        emit signalTaskItemDescription(tr("Preparing the preview: frame %1 of %2")
                                       .arg(m_proxyBuilder->done()).arg(m_proxyBuilder->total()));
    }
}

void AbstractFrameSource_sV::slotProxyFinished()
{
    if (m_progressTimer != nullptr) {
        m_progressTimer->stop();
        m_progressTimer->deleteLater();
        m_progressTimer = nullptr;
    }
    if (m_proxyBuilder != nullptr) {
        m_proxyError = m_proxyBuilder->error();
        m_proxyBuilder->deleteLater();
        m_proxyBuilder = nullptr;
    }
    emit signalTaskProgress(int(framesCount()));
    emit signalPreviewProgress(m_proxyError.isEmpty() ? 100 : -1);
    emit signalPreviewSegmentsReady();
    emit signalAllTasksFinished();
    if (m_project != nullptr) {
        m_project->maintainCache(); // the proxy may have exceeded the disk budget
    }
}

void AbstractFrameSource_sV::slotAbortInitialization()
{
    if (m_proxyBuilder != nullptr) {
        m_proxyBuilder->stop();
    }
}
