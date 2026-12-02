/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "imagesRenderTarget_sV.h"

#include <QtCore/QFileInfo>
#include <QtCore/QObject>

#include <QtCore/QDebug>

ImagesRenderTarget_sV::ImagesRenderTarget_sV(RenderTask_sV *parentRenderTask) :
    AbstractRenderTarget_sV(parentRenderTask),
    m_skipExisting(false)
{
    m_targetDir = QDir::temp();
    m_filenamePattern = "rendered-%1.jpg";
}

void ImagesRenderTarget_sV::setTargetDir(const QDir dir)
{
    m_targetDir = dir;
}

bool ImagesRenderTarget_sV::setFilenamePattern(const QString pattern)
{
    if (pattern.contains("%1")) {
        m_filenamePattern = pattern;
        return true;
    }
    return false;
}

void ImagesRenderTarget_sV::openRenderTarget() noexcept(false)
{
    if (!m_targetDir.exists() && !m_targetDir.mkpath(".")) {
        throw Error_sV(QObject::tr("Could not create the output directory %1.").arg(m_targetDir.absolutePath()));
    }
    if (!QFileInfo(m_targetDir.absolutePath()).isWritable()) {
        throw Error_sV(QObject::tr("The output directory %1 is not writable.").arg(m_targetDir.absolutePath()));
    }
}

void ImagesRenderTarget_sV::slotConsumeFrame(const QImage &image, const int frameNumber)
{
    if (!m_targetDir.exists()) {
        m_targetDir.mkpath(".");
    }
    QString path = m_targetDir.absoluteFilePath(m_filenamePattern.arg(frameNumber+1, 5, 10, QChar::fromLatin1('0')));

    bool ok;
    ok = image.save(path);
    if (!ok) {
        qDebug() << "  Writing image to " << path << " failed!";
        throw Error_sV(QObject::tr("Could not write the image %1.").arg(path));
    } else {
        qDebug() << "  Saved frame number " << frameNumber << " to " << path;
    }
}

QString ImagesRenderTarget_sV::framePath(const int frameNumber) const
{
    return m_targetDir.absoluteFilePath(m_filenamePattern.arg(frameNumber+1, 5, 10, QChar::fromLatin1('0')));
}

bool ImagesRenderTarget_sV::skipFrame(const int frameNumber) const
{
    if (!m_skipExisting) {
        return false;
    }
    const QFileInfo info(framePath(frameNumber));
    return info.isFile() && info.size() > 0;
}
