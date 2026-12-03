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
#include "../media/proxy_sV.h"

#include <QPainter>
#include <QTimer>

namespace {
/// Frames kept in memory (original and small), in KiB
const int FrameCacheKiB = 256 * 1024;
}

AbstractFrameSource_sV::AbstractFrameSource_sV(const Project_sV *project) :
    m_project(project),
    m_frames(FrameCacheKiB),
    m_proxyBuilder(nullptr),
    m_progressTimer(nullptr)
{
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
    return CacheLocation_sV::sourceDir(fingerprint(), "proxy").absolutePath();
}

QImage AbstractFrameSource_sV::frameAt(const uint frame, const FrameSize size) noexcept(false)
{
    if (frameSize().isEmpty()) {
        return QImage(); // empty source
    }
    if (int64_t(frame) >= framesCount()) {
        throw Error_sV(tr("Frame %1 does not exist; the source has %2 frames.").arg(frame).arg(framesCount()));
    }
    QMutexLocker lock(&m_frameMutex);
    const qint64 key = qint64(frame) * 2 + (size == FrameSize_Small ? 1 : 0);
    if (QImage *cached = m_frames.object(key)) {
        return *cached;
    }
    QImage image;
    if (size == FrameSize_Small) {
        const qint64 origKey = qint64(frame) * 2;
        QImage orig = m_frames.contains(origKey) ? *m_frames.object(origKey) : readFrame(frame);
        image = orig.scaled(smallSize(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    } else {
        image = readFrame(frame);
    }
    if (image.isNull()) {
        throw Error_sV(tr("Frame %1 could not be read.").arg(frame));
    }
    m_frames.insert(key, new QImage(image), qMax(1, int(image.sizeInBytes() / 1024)));
    return image;
}

QImage AbstractFrameSource_sV::previewFrame(const uint frame)
{
    QMutexLocker lock(&m_previewMutex);
    if (fingerprint().isEmpty()) {
        return QImage();
    }
    if (!m_proxyReader) {
        m_proxyReader.reset(new ProxyReader_sV(proxyDir()));
    }
    if (m_proxyReader->available(frame)) {
        try {
            return m_proxyReader->image(frame);
        } catch (Error_sV &err) {
            qWarning() << "Preview of frame" << frame << ":" << err.message();
        }
    }
    // Placeholder until the proxy of this frame is ready
    QImage placeholder(Proxy_sV::sizeFor(frameSize()), QImage::Format_RGB32);
    placeholder.fill(QColor(40, 40, 40));
    QPainter p(&placeholder);
    p.setPen(QColor(200, 200, 200));
    p.drawText(placeholder.rect(), Qt::AlignCenter, tr("Preparing preview …"));
    return placeholder;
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
    emit signalAllTasksFinished();
}

void AbstractFrameSource_sV::slotAbortInitialization()
{
    if (m_proxyBuilder != nullptr) {
        m_proxyBuilder->stop();
    }
}
