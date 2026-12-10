/*
slowmoUI is a user interface for slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "frameMonitor.h"
#include "ui_frameMonitor.h"

#include <QImage>
#include <QPainter>
#include <QDebug>
#include <QSettings>

FrameMonitor::FrameMonitor(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::FrameMonitor)
{
    ui->setupUi(this);
}

FrameMonitor::~FrameMonitor()
{
    delete ui;
}

void FrameMonitor::slotClear()
{
    m_waiting = false;
    m_progress = 0;
    updateMessage();
    ui->imageDisplay->clearImage();
}

void FrameMonitor::slotShowNotReady()
{
    m_waiting = true;
    updateMessage();
}

void FrameMonitor::slotSetPreviewProgress(int percent)
{
    m_progress = percent;
    updateMessage();
}

void FrameMonitor::slotSetHint(const QString &hint)
{
    m_hint = hint;
    updateMessage();
}

void FrameMonitor::updateMessage()
{
    QString message = m_hint;
    if (m_waiting) {
        message = m_progress < 0 ? tr("No preview available")
                                 : tr("Preparing preview … %1 %").arg(qBound(0, m_progress, 99));
    }
    ui->imageDisplay->setMessage(message);
}

void FrameMonitor::slotLoadImage(const QImage &image)
{
    if (!image.isNull()) {
        m_waiting = false;
        updateMessage();
        ui->imageDisplay->loadImage(image);
        ui->imageDisplay->update();
    }
}
