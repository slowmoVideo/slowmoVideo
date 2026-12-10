/*
slowmoUI is a user interface for slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef INPUTMONITOR_H
#define INPUTMONITOR_H

#include <QWidget>
#include <QImage>

namespace Ui {
    class FrameMonitor;
}

/**
  \brief Shows input frames at the mouse position.
  */
class FrameMonitor : public QWidget
{
    Q_OBJECT

public:
    explicit FrameMonitor(QWidget *parent = 0);
    ~FrameMonitor();

public slots:
    void slotLoadImage(const QImage &image);
    /// Shows no frame
    void slotClear();
    /// The requested frame is not ready yet: shows "Preparing preview … N %" until the next frame
    void slotShowNotReady();
    /// Progress of building the preview in percent; negative if it failed (spec 007, H3)
    void slotSetPreviewProgress(int percent);
    /// Text shown instead of a frame, e.g. when no video is loaded; empty for none
    void slotSetHint(const QString &hint);

private:
    Ui::FrameMonitor *ui;
    bool m_waiting = false;
    int m_progress = 0;
    QString m_hint;
    void updateMessage();
};

#endif // INPUTMONITOR_H
