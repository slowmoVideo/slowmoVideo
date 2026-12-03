/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef IMAGESRENDERTARGET_SV_H
#define IMAGESRENDERTARGET_SV_H

#include "abstractRenderTarget_sV.h"

#include <QtCore/QDir>

class RenderTask_sV;

class ImagesRenderTarget_sV : public AbstractRenderTarget_sV
{
public:
    ImagesRenderTarget_sV(RenderTask_sV *parentRenderTask);

    /// Throws an error if the target directory cannot be created or written to.
    virtual void openRenderTarget() noexcept(false);
    virtual void closeRenderTarget() noexcept(false) {} ;


    void setTargetDir(const QDir dir);
    bool setFilenamePattern(const QString pattern);
    /// Do not render frames whose image file already exists (#47)
    void setSkipExisting(bool skip) { m_skipExisting = skip; }
    bool skipFrame(const int frameNumber) const override;
    /// Write PNG and TIFF files with 16 bit per channel (other formats are 8 bit; spec 006, 6c)
    void setSixteenBit(bool sixteenBit) { m_sixteenBit = sixteenBit; }
    /// True if files named like \c pattern can be written with 16 bit per channel
    static bool supportsSixteenBit(const QString &pattern);

public slots:
    void slotConsumeFrame(const cv::Mat &image, const int frameNumber) override;

private:
    QDir m_targetDir;
    QString m_filenamePattern;
    bool m_skipExisting;
    bool m_sixteenBit = false;

    QString framePath(const int frameNumber) const;
};

#endif // IMAGESRENDERTARGET_SV_H
