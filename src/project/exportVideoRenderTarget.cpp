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
#include "media/mediaRemux_sV.h"
#include "renderRecord_sV.h"

#include <QtCore/QElapsedTimer>
#include <cmath>
#include <cstdio>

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

MediaSink_sV *exportVideoRenderTarget::createSink(const QString &file)
{
    bool known;
    const MediaSink_sV::Preset preset = MediaSink_sV::presetFromId(m_vcodec, &known);
    if (!known) {
        qWarning() << "Unknown video codec" << m_vcodec << "in the project; using"
                   << MediaSink_sV::presetName(preset);
    }
    const Fps_sV fps = renderTask()->fps();
    return new MediaSink_sV(file, renderTask()->resolution(), fps.num, fps.den, preset, m_codecOptions, true);
}

QString exportVideoRenderTarget::partFile() const
{
    const QFileInfo info(m_filename);
    return info.absoluteDir().filePath(info.completeBaseName() + ".resume-part." + info.suffix());
}

bool exportVideoRenderTarget::canAppendTo(const QString &file, const QString &probeFile, QString *why)
{
    {
        // One black frame with the same encoder settings, read back as the joining will see it
        std::unique_ptr<MediaSink_sV> probe(createSink(probeFile));
        probe->write(cv::Mat(probe->size().height(), probe->size().width(), CV_16UC3, cv::Scalar(0, 0, 0)));
        probe->finish();
    }
    const bool ok = MediaRemux_sV::canJoin(file, probeFile, why);
    QFile::remove(probeFile);
    return ok;
}

void exportVideoRenderTarget::openRenderTarget() noexcept(false)
{
    if (m_filename.isEmpty()) {
        throw Error_sV(QObject::tr("No output file given."));
    }
    m_filename = QFileInfo(m_filename).absoluteFilePath();
    QDir outDir = QFileInfo(m_filename).absoluteDir();
    if (!outDir.exists() && !outDir.mkpath(".")) {
        throw Error_sV(QObject::tr("Could not create the output directory %1.").arg(outDir.absolutePath()));
    }

    m_writeFile = m_resumeFrames > 0 ? partFile() : m_filename;
    QFile::remove(partFile());
    QString why;
    if (m_resumeFrames > 0 && !canAppendTo(m_filename, partFile(), &why)) {
        throw Error_sV(why);
    }
    m_sink.reset();
    m_sink.reset(createSink(m_writeFile));
    const Fps_sV fps = renderTask()->fps();
    qDebug() << "Encoding" << m_writeFile << "with" << m_sink->encoderName() << m_sink->size() << fps.toString();

    // The record says which render the file belongs to; updated about every 2 s of video
    m_written = m_resumeFrames;
    m_recordInterval = qMax(1, int(std::lround(2 * fps.fps())));
    m_record.reset(new RenderRecord_sV);
    m_record->output = m_filename;
    m_record->hash = RenderRecord_sV::settingsHash(renderTask(), m_vcodec, m_codecOptions);
    m_record->framesWritten = m_written;
    m_record->framesTotal = renderTask()->framesTotal();
    if (!m_record->save(renderTask()->project())) {
        qWarning() << "Could not write" << RenderRecord_sV::path(renderTask()->project());
    }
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
    m_written++;
    if (m_record && m_written % m_recordInterval == 0) {
        m_record->framesWritten = m_written;
        m_record->save(renderTask()->project());
    }
}

void exportVideoRenderTarget::closeRenderTarget() noexcept(false)
{
    if (!m_sink) {
        return;
    }
    m_sink->finish();
    qDebug() << m_sink->framesWritten() << "frames written to" << m_writeFile;
    m_sink.reset();

    // MP4 and MOV were written in fragments: copy them into a regular file. A resumed render is
    // joined to the frames kept from the earlier one.
    const QString suffix = QFileInfo(m_filename).suffix().toLower();
    const bool fragmented = suffix == "mp4" || suffix == "mov" || suffix == "m4v";
    if (m_resumeFrames > 0 || fragmented) {
        const QFileInfo info(m_filename);
        const QString joined = info.absoluteDir().filePath("." + info.completeBaseName() + ".joining." + info.suffix());
        QElapsedTimer timer;
        timer.start();
        if (m_resumeFrames > 0) {
            MediaRemux_sV::join(m_filename, m_resumeFrames, m_writeFile, joined);
        } else {
            MediaRemux_sV::remux(m_writeFile, joined);
        }
        if (std::rename(joined.toLocal8Bit().constData(), m_filename.toLocal8Bit().constData()) != 0) {
            throw Error_sV(QObject::tr("Could not replace %1 with the finished video %2.").arg(m_filename, joined));
        }
        if (m_writeFile != m_filename) {
            QFile::remove(m_writeFile);
        }
        qDebug() << "Finished" << m_filename << "by stream copy in" << timer.elapsed() << "ms";
    }
    if (m_record) {
        m_record->framesWritten = m_written;
        m_record->complete = m_written >= m_record->framesTotal;
        m_record->save(renderTask()->project());
    }
}
