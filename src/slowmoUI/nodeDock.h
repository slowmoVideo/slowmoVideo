/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef NODEDOCK_H
#define NODEDOCK_H

#include <QWidget>

class Project_sV;
class QComboBox;
class QDoubleSpinBox;
class QLabel;

/**
  \brief Shows and edits the selected node: output and source time, and the speed and
  curve type of the segments on both sides (#175).

  Every edit is one undo step. Values are limited to what the curve allows.
  */
class NodeDock : public QWidget
{
    Q_OBJECT
public:
    explicit NodeDock(Project_sV *project, QWidget *parent = nullptr);

    void load(Project_sV *project);

public slots:
    /// Reads the selected node again (selection, drag, undo)
    void slotRefresh();

private slots:
    void slotOutTimeChanged(double seconds);
    void slotOutFrameChanged(double frame);
    void slotSourceTimeChanged(double seconds);
    void slotSourceFrameChanged(double frame);
    void slotLeftSpeedChanged(double percent);
    void slotRightSpeedChanged(double percent);
    void slotLeftTypeChanged(int index);
    void slotRightTypeChanged(int index);

private:
    Project_sV *m_project;
    int m_node; ///< Index of the selected node, or -1
    bool m_updating;

    QLabel *m_hint;
    QWidget *m_fields;
    QDoubleSpinBox *m_outTime;
    QDoubleSpinBox *m_outFrame;
    QDoubleSpinBox *m_sourceTime;
    QDoubleSpinBox *m_sourceFrame;
    QDoubleSpinBox *m_leftSpeed;
    QDoubleSpinBox *m_rightSpeed;
    QComboBox *m_leftType;
    QComboBox *m_rightType;
    QLabel *m_outRange;
    QLabel *m_sourceRange;
    QLabel *m_leftRange;
    QLabel *m_rightRange;

    double outFps() const;
    double sourceFps() const;
    void setPosition(double x, double y);
    void setSpeed(int leftIndex, double percent);
    void setCurveType(int leftIndex, int comboIndex);
    static void setValue(QDoubleSpinBox *box, double min, double max, double value);
};

#endif // NODEDOCK_H
