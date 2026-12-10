/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef IMAGESFRAMESOURCE_SV_H
#define IMAGESFRAMESOURCE_SV_H

#include "abstractFrameSource_sV.h"
#include <QtCore/QStringList>
#include <QtCore/QDir>
#include <QtCore/QSize>

class Project_sV;

/**
  \todo Allow re-ordering of images
  \todo Check image resolution more efficiently for large number of images
  \todo Support OpenEXR or similar through ffmpeg. 16-bit images.
  */
class ImagesFrameSource_sV : public AbstractFrameSource_sV
{
    Q_OBJECT
public:
    ImagesFrameSource_sV(Project_sV *project, QStringList images) noexcept(false);

    static QString validateImages(const QStringList images);

    int64_t framesCount() const override;
    const Fps_sV* fps() const override;
    QSize frameSize() const override { return m_size; }

    const QStringList inputFiles() const;
    QString fingerprint() const override { return m_fingerprint; }

protected:
    cv::Mat readFrame(int64_t frame) noexcept(false) override;
    ProxyBuilder_sV *createProxyBuilder() override;

private:
    QStringList m_imagesList;
    QString m_fingerprint;
    QSize m_size;
    Fps_sV m_fps;
};

#endif // IMAGESFRAMESOURCE_SV_H
