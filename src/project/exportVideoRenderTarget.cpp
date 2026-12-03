/*
This file is part of slowmoVideo.
Copyright (C) 2014 Valery Brasseur <vbrasseur@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include <QtCore/QObject>
#include <QtCore/QFileInfo>

#include "exportVideoRenderTarget.h"
#include "renderTask_sV.h"
#include "../lib/video_enc.h"


exportVideoRenderTarget::exportVideoRenderTarget(RenderTask_sV *parentRenderTask) :
    AbstractRenderTarget_sV(parentRenderTask)
{

	m_targetDir = parentRenderTask->getRenderDirectory();
    m_filenamePattern = "rendered-%1.png";
    
    first = 0;
    m_framesWritten = 0;
}

exportVideoRenderTarget::~exportVideoRenderTarget()
{
    qDebug() << "Closing exporter.";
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
    if (!QFileInfo(outDir.absolutePath()).isWritable()) {
        throw Error_sV(QObject::tr("The output directory %1 is not writable.").arg(outDir.absolutePath()));
    }

    if (!m_targetDir.exists() && !m_targetDir.mkpath(".")) {
        throw Error_sV(QObject::tr("Could not create the directory %1 for temporary frames.").arg(m_targetDir.absolutePath()));
    }
    // Remove frames of an earlier render; ffmpeg would otherwise append them to the video.
    const QStringList stale = m_targetDir.entryList(QStringList() << m_filenamePattern.arg("*"), QDir::Files);
    for (const QString &file : stale) {
        m_targetDir.remove(file);
    }
    first = 0;
    m_framesWritten = 0;
}

void exportVideoRenderTarget::setTargetFile(const QString &filename)
{
    m_filename = filename;
}
void exportVideoRenderTarget::setVcodec(const QString &codec)
{
    m_vcodec = codec;
}

void exportVideoRenderTarget::slotConsumeFrame(const QImage &image, const int frameNumber)
{
    if (!m_targetDir.exists()) {
        m_targetDir.mkpath(".");
    }
    QString path = m_targetDir.absoluteFilePath(m_filenamePattern.arg(frameNumber+1, 5, 10, QChar::fromLatin1('0')));

    bool ok;
    ok = image.save(path);
    if (!ok) {
        qDebug() << "  Writing image to " << path << " failed!";
        throw Error_sV(QObject::tr("Could not write the frame %1.").arg(path));
    } else {
        m_framesWritten++;
        qDebug() << "  Saved frame number " << frameNumber << " to " << path;
    }
    if (first == 0)
	first = frameNumber + 1;
}

void exportVideoRenderTarget::closeRenderTarget() noexcept(false)
{	
	VideoWriter* writer;

	qDebug() << "exporting temporary frame to Video" << m_filename << " using codec " << m_vcodec << "starting at " << first;
	if (m_vcodec.isEmpty()) 
		writer = CreateVideoWriter(m_filename.toStdString().c_str(),
			renderTask()->resolution().width(),
			renderTask()->resolution().height(),
			renderTask()->fps().fps(),0);
	else
		writer = CreateVideoWriter(m_filename.toStdString().c_str(),
			renderTask()->resolution().width(),
			renderTask()->resolution().height(),
			renderTask()->fps().fps(),m_vcodec.toStdString().c_str());
   
    if (writer == 0) {
        throw Error_sV(QObject::tr("Video could not be prepared .\n"));
    }
	renderTask()->setupProgress(QObject::tr("Encoding the video …"), qMax(1, m_framesWritten));
	int result = exportFrames(writer, m_targetDir.absoluteFilePath(m_filenamePattern.arg("%05d")).toStdString().c_str(),first,renderTask());
	const QString error = writer->errorMessage();
	ReleaseVideoWriter( &writer );
	if (result != 0) {
		throw Error_sV(error.isEmpty() ? QObject::tr("Encoding the video failed.") : error);
	}

    // The frames are in the project cache only for encoding; remove them (spec 005)
    const QStringList frames = m_targetDir.entryList(QStringList() << m_filenamePattern.arg("*"), QDir::Files);
    for (const QString &file : frames) {
        m_targetDir.remove(file);
    }
    QDir().rmdir(m_targetDir.absolutePath()); // only if empty
}

  



