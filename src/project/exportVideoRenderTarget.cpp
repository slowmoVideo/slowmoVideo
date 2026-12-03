/*
This file is part of slowmoVideo.
Copyright (C) 2014 Valery Brasseur <vbrasseur@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "exportVideoRenderTarget.h"
#include "renderTask_sV.h"
#include "media/mediaSink_sV.h"

#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QObject>

exportVideoRenderTarget::exportVideoRenderTarget(RenderTask_sV *parentRenderTask) :
    AbstractRenderTarget_sV(parentRenderTask)
{
}

exportVideoRenderTarget::~exportVideoRenderTarget()
{
    // A stopped or failed render: MediaSink_sV finishes the file, so the frames so far play.
}

void exportVideoRenderTarget::openRenderTarget() noexcept(false)
{
    if (m_filename.isEmpty()) {
        throw Error_sV(QObject::tr("No output file given."));
    }
    QDir outDir = QFileInfo(m_filename).absoluteDir();
    if (!outDir.exists() && !outDir.mkpath(".")) {
        throw Error_sV(QObject::tr("Could not create the output directory %1.").arg(outDir.absolutePath()));
    }

    bool known;
    const MediaSink_sV::Preset preset = MediaSink_sV::presetFromId(m_vcodec, &known);
    if (!known) {
        qWarning() << "Unknown video codec" << m_vcodec << "in the project; using"
                   << MediaSink_sV::presetName(preset);
    }
    const Fps_sV fps = renderTask()->fps();
    m_sink.reset();
    m_sink.reset(new MediaSink_sV(m_filename, renderTask()->resolution(), fps.num, fps.den, preset, m_codecOptions));
    qDebug() << "Encoding" << m_filename << "with" << m_sink->encoderName() << m_sink->size() << fps.toString();
}

void exportVideoRenderTarget::setTargetFile(const QString &filename)
{
    m_filename = filename;
}

void exportVideoRenderTarget::setVcodec(const QString &codec)
{
    m_vcodec = codec;
}

void exportVideoRenderTarget::setCodecOptions(const QString &options)
{
    m_codecOptions = options;
}

void exportVideoRenderTarget::slotConsumeFrame(const cv::Mat &image, const int frameNumber)
{
    Q_UNUSED(frameNumber);
    if (!m_sink) {
        throw Error_sV(QObject::tr("The video %1 is not open.").arg(m_filename));
    }
    m_sink->write(image);
}

void exportVideoRenderTarget::closeRenderTarget() noexcept(false)
{
    if (m_sink) {
        m_sink->finish();
        qDebug() << m_sink->framesWritten() << "frames written to" << m_filename;
        m_sink.reset();
    }
}
