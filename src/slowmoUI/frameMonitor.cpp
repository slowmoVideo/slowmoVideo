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
    ui->imageDisplay->clearImage();
}

void FrameMonitor::slotLoadImage(const QImage &image)
{
    if (!image.isNull()) {
        ui->imageDisplay->loadImage(image);
        ui->imageDisplay->update();
    }
}
