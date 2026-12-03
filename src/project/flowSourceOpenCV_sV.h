/*
This file is part of slowmoVideo.
Copyright (C) 2012  Lucas Walter
              2012  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef FLOWSOURCEOPENCV_SV_H
#define FLOWSOURCEOPENCV_SV_H

#include "abstractFlowSource_sV.h"

#include <QtCore/QDir>

/**
  \brief Optical flow with OpenCV's DIS (Dense Inverse Search), preset "medium".

  DIS replaced Farneback, Dual TV-L1 and the external V3D flowBuilder: it was the best and
  the fastest in the comparison of spec 006, Step 0.
  */
class FlowSourceOpenCV_sV : public AbstractFlowSource_sV
{

public:
    FlowSourceOpenCV_sV(Project_sV *project);
    ~FlowSourceOpenCV_sV() {}

    virtual std::shared_ptr<const FlowField_sV> computedFlow(uint leftFrame, uint rightFrame, FrameSize frameSize) noexcept(false);
    virtual const QString flowPath(const uint leftFrame, const uint rightFrame, const FrameSize frameSize = FrameSize_Orig) const;
};

#endif // FLOWSOURCEOPENCV_SV_H
