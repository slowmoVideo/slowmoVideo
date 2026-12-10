/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "shutterFunctionFrame.h"

#include "lib/defs_sV.hpp"
#include "../canvas.h"
#include <QtCore/QDebug>
#include <QtGui/QPainter>
#include <QtGui/QMouseEvent>

ShutterFunctionFrame::ShutterFunctionFrame(QWidget *parent, Qt::WindowFlags f) :
    QFrame(parent, f),
    m_frameHeight(100)
{
}
void ShutterFunctionFrame::updateValues(float y, float dy, float fps, float sourceFps)
{
    m_y = y;
    m_dy = dy;
    m_fps = fps > 0 ? fps : 24;
    m_sourceFps = sourceFps > 0 ? sourceFps : m_fps;
    setToolTip(tr("Shutter length along the segment, in frame intervals: one grid line is 360° "
                  "(open for the whole frame). Scroll to zoom."));
}

float ShutterFunctionFrame::intervals(float t)
{
    // The function value times fps is the blur length in source frames (003 B13);
    // one frame interval is dy*sourceFps source frames.
    const float frames = m_function.evaluate(t, t, m_fps, m_y, m_dy) * m_fps;
    const float interval = qAbs(m_dy) * m_sourceFps;
    return interval > 1e-6f ? frames / interval : 0;
}

void ShutterFunctionFrame::paintEvent(QPaintEvent *e)
{
    qDebug() << "Repainting shutter curve";
    QFrame::paintEvent(e);

    int x, y;

    QPainter p(this);
    p.fillRect(rect(), Canvas::backgroundCol);

    m_frameHeight = qMax(1, m_frameHeight);
    y = m_frameHeight;
    while (y < height()) {
        p.setPen(Canvas::gridCol);
        if ((y % m_frameHeight) % 10 == 0) {
            p.setPen(Canvas::fatGridCol);
        }
        p.drawLine(0, height()-1 - y, width()-1, height()-1 - y);
        y += m_frameHeight;
    }


    p.setPen(Canvas::lineCol);

    float t;
    for (x = 0; x < width(); x++) {
        t = float(x)/width();
        y = height()-1 - m_frameHeight*intervals(t);
        p.drawPoint(x, y);
    }
}

void ShutterFunctionFrame::wheelEvent(QWheelEvent *e)
{
    const QPoint angle = e->angleDelta();
    const int wheelDelta = qAbs(angle.y()) >= qAbs(angle.x()) ? angle.y() : angle.x();
    if (wheelDelta > 0) {
        int old = m_frameHeight;
        m_frameHeight *= 1.4;
        if (m_frameHeight == old) {
            m_frameHeight++;
        }
    } else {
        m_frameHeight /= 1.4;
        if (m_frameHeight < 1) {
            m_frameHeight = 1;
        }
    }
    repaint();
}

void ShutterFunctionFrame::slotDisplayFunction(const QString &function)
{
    m_function.updateFunction(function);

    float max = qMax(intervals(0), qMax(intervals(.5), intervals(1)));
    if (max > 50) {
        max = 50;
    }
    if (height() < 10) {
        // Not laid out yet (e.g. hidden): keep the scale, it would shrink to 0
    } else if (max > .1) {
        while (m_frameHeight*max > height()) {
            m_frameHeight /= 1.4;
        }
        while (m_frameHeight*max < height()/5) {
            m_frameHeight = qMax(m_frameHeight + 1, int(m_frameHeight * 1.4)); // 1*1.4 would stay 1
        }
        while (m_frameHeight > height()) {
            m_frameHeight /= 1.4;
        }
        m_frameHeight = qMax(1, m_frameHeight);
    } else {
        max = .5;
    }
    repaint();
}
