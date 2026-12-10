/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef EMPTYFRAMESOURCE_H
#define EMPTYFRAMESOURCE_H

#include "abstractFrameSource_sV.h"

class EmptyFrameSource_sV : public AbstractFrameSource_sV
{
    Q_OBJECT

public:
    EmptyFrameSource_sV(const Project_sV *project);
    ~EmptyFrameSource_sV() {}

    bool initialized() const override { return true; }

    int64_t framesCount() const override { return 1000; }
    const Fps_sV* fps() const override { return &m_fps; }
    QSize frameSize() const override { return QSize(); }
    QImage previewFrame(const uint) override { return QImage(); }

protected:
    cv::Mat readFrame(int64_t) override { return cv::Mat(); }

private:
    Fps_sV m_fps;
};

#endif // EMPTYFRAMESOURCE_H
