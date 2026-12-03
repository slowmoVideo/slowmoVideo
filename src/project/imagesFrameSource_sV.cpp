/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "imagesFrameSource_sV.h"
#include "project_sV.h"
#include "cacheLocation_sV.h"
#include "../media/proxy_sV.h"

#include <QtCore/QFileInfo>
#include <QtCore/QDebug>
#include <QtGui/QImageReader>

ImagesFrameSource_sV::ImagesFrameSource_sV(Project_sV *project, QStringList images) noexcept(false) :
    AbstractFrameSource_sV(project),
    m_fps(24, 1)
{
    QString msg = validateImages(images);
    if (msg.length() > 0) {
        throw FrameSourceError("Image frame source: " + msg);
    }

    m_imagesList.append(images);
    m_imagesList.sort();

    QImage repImage(m_imagesList.at(0));
    if (repImage.isNull()) {
        qDebug() << "Image is null: " << m_imagesList.at(0);
        qDebug() << "Supported image formats: " << QImageReader::supportedImageFormats();
        throw FrameSourceError(QString("Cannot read image: %1").arg(m_imagesList.at(0)));
    }
    m_size = repImage.size();
    if (m_size.isEmpty()) {
        throw FrameSourceError(QString("Image read from %1 is empty.").arg(m_imagesList.at(0)));
    }

    // The proxy depends only on the input images: source tier of the cache
    m_fingerprint = CacheLocation_sV::sourceFingerprint(m_imagesList);
}

QString ImagesFrameSource_sV::validateImages(const QStringList images)
{
    if (images.size() == 0) { return tr("No images selected."); }

    QSize size = QImageReader(images.at(0)).size();
    for (int i = 0; i < images.length(); i++) {
        const QSize s = QImageReader(images.at(i)).size();
        if (s != size) {
            return tr("Image %1 is not of the same size (%2) as the first image (%3).")
                    .arg(images.at(i)).arg(toString(s)).arg(toString(size));
        }
    }
    return QString();
}

const QStringList ImagesFrameSource_sV::inputFiles() const
{
    return m_imagesList;
}

int64_t ImagesFrameSource_sV::framesCount() const
{
    return m_imagesList.size();
}

const Fps_sV* ImagesFrameSource_sV::fps() const
{
    return &m_fps;
}

QImage ImagesFrameSource_sV::readFrame(int64_t frame) noexcept(false)
{
    QImage image(m_imagesList.at(int(frame)));
    if (image.isNull()) {
        throw FrameSourceError(tr("Cannot read the image %1.").arg(m_imagesList.at(int(frame))));
    }
    return image.convertToFormat(QImage::Format_RGB32);
}

ProxyBuilder_sV *ImagesFrameSource_sV::createProxyBuilder()
{
    return new ProxyBuilder_sV(proxyDir(), m_imagesList);
}
