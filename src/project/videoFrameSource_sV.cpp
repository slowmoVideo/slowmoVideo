/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "videoFrameSource_sV.h"
#include "project_sV.h"
#include "cacheLocation_sV.h"
#include "../media/mediaError_sV.h"
#include "../media/mediaSource_sV.h"
#include "../media/proxy_sV.h"

#include <QtCore/QElapsedTimer>
#include <QtCore/QFileInfo>

VideoFrameSource_sV::VideoFrameSource_sV(const Project_sV *project, const QString &filename) noexcept(false) :
    AbstractFrameSource_sV(project),
    m_inFile(QFileInfo(filename).absoluteFilePath()),
    m_fps(1, 1)
{
    if (!QFileInfo(filename).exists()) {
        throw FrameSourceError(tr("Video file %1 does not exist!").arg(filename));
    }
    try {
        m_info = MediaInfo_sV::probe(m_inFile);
        m_fps = Fps_sV(m_info.rateNum, m_info.rateDen);

        // Frame index: from the source tier of the cache, or built by reading the packets
        m_fingerprint = CacheLocation_sV::sourceFingerprint(QStringList() << m_inFile);
        const QDir dir = CacheLocation_sV::sourceDir(m_fingerprint);
        const QString indexFile = dir.absoluteFilePath("index.bin");
        auto index = std::make_shared<FrameIndex_sV>();
        if (!index->load(indexFile)) {
            QElapsedTimer timer;
            timer.start();
            *index = FrameIndex_sV::scan(m_inFile);
            dir.mkpath(".");
            if (!index->save(indexFile)) {
                qWarning() << "Could not save the frame index to" << indexFile;
            }
            qDebug() << "Frame index of" << m_inFile << "built in" << timer.elapsed() << "ms";
        }
        m_index = index;
        m_info.frameCount = m_index->size();
        m_info.vfr = m_index->isVfr();
    } catch (Error_sV &err) {
        throw FrameSourceError(err.message());
    }
    qDebug().nospace() << "Video " << m_inFile << ": " << m_info.codec << " " << m_info.width << "×" << m_info.height
                       << " " << m_info.pixelFormat << ", " << m_info.rateNum << "/" << m_info.rateDen << " fps, "
                       << m_info.frameCount << " frames" << (m_info.vfr ? " (VFR)" : "");
}

VideoFrameSource_sV::~VideoFrameSource_sV()
{
}

int64_t VideoFrameSource_sV::framesCount() const
{
    return m_index->size();
}

const Fps_sV* VideoFrameSource_sV::fps() const
{
    return &m_fps;
}

QSize VideoFrameSource_sV::frameSize() const
{
    return QSize(m_info.displayWidth(), m_info.displayHeight());
}

const QString VideoFrameSource_sV::videoFile() const
{
    return m_inFile;
}

cv::Mat VideoFrameSource_sV::readFrame(int64_t frame) noexcept(false)
{
    if (!m_source) {
        m_source.reset(new MediaSource_sV(m_inFile, m_index));
    }
    // 16 bit, so that 10- and 12-bit sources keep their precision, and 8-bit sources keep the
    // precision of the conversion from YUV (spec 006, 6c). About 3 ms more per 1080p frame than
    // converting to 8 bit.
    return m_source->frame(frame);
}

ProxyBuilder_sV *VideoFrameSource_sV::createProxyBuilder()
{
    return new ProxyBuilder_sV(proxyDir(), m_inFile, m_index);
}
