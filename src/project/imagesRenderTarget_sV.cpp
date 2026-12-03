/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "imagesRenderTarget_sV.h"

#include "../media/mediaSource_sV.h"

#include <QtCore/QFileInfo>
#include <QtCore/QObject>

#include <QtCore/QDebug>

#include <opencv2/imgcodecs.hpp>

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

bool ImagesRenderTarget_sV::supportsSixteenBit(const QString &pattern)
{
    const QString suffix = QFileInfo(pattern).suffix().toLower();
    return suffix == "png" || suffix == "tif" || suffix == "tiff";
}

void ImagesRenderTarget_sV::slotConsumeFrame(const cv::Mat &image, const int frameNumber)
{
    if (!m_targetDir.exists()) {
        m_targetDir.mkpath(".");
    }
    QString path = framePath(frameNumber);

    bool ok;
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (supportsSixteenBit(path) && (m_sixteenBit || suffix != "png")) {
        // OpenCV: 16-bit PNG and TIFF, and 8-bit TIFF (Qt needs a plugin for TIFF)
        try {
            if (m_sixteenBit) {
                ok = cv::imwrite(path.toStdString(), image);
            } else {
                cv::Mat bgr8;
                image.convertTo(bgr8, CV_8U, 1.0 / 257); // as toQImage()
                ok = cv::imwrite(path.toStdString(), bgr8);
            }
        } catch (cv::Exception &err) {
            qWarning() << "Writing" << path << "failed:" << err.what();
            ok = false;
        }
    } else {
        ok = toQImage(image).save(path);
    }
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
