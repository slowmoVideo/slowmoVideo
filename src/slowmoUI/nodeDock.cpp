/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "nodeDock.h"

#include "project/project_sV.h"
#include "project/projectPreferences_sV.h"
#include "project/abstractFrameSource_sV.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QLabel>
#include <QVBoxLayout>

namespace {
QDoubleSpinBox *spinBox(int decimals, const QString &suffix)
{
    auto *box = new QDoubleSpinBox();
    box->setDecimals(decimals);
    box->setSuffix(suffix);
    // One edit (Enter, focus change, arrow click) is one undo step, not every keystroke
    box->setKeyboardTracking(false);
    box->setAccelerated(true);
    return box;
}
QComboBox *curveTypeBox()
{
    auto *box = new QComboBox();
    box->addItem(QObject::tr("Linear"), CurveType_Linear);
    box->addItem(QObject::tr("Bézier"), CurveType_Bezier);
    return box;
}
}

NodeDock::NodeDock(Project_sV *project, QWidget *parent) :
    QWidget(parent),
    m_project(nullptr),
    m_node(-1),
    m_updating(false)
{
    m_hint = new QLabel();
    m_hint->setWordWrap(true);

    m_outTime = spinBox(4, tr(" s"));
    m_outFrame = spinBox(2, "");
    m_sourceTime = spinBox(4, tr(" s"));
    m_sourceFrame = spinBox(2, "");
    m_leftSpeed = spinBox(3, tr(" %"));
    m_rightSpeed = spinBox(3, tr(" %"));
    m_leftType = curveTypeBox();
    m_rightType = curveTypeBox();
    m_outRange = new QLabel();
    m_sourceRange = new QLabel();
    m_leftRange = new QLabel();
    m_rightRange = new QLabel();
    m_outFrame->setPrefix(tr("frame "));
    m_sourceFrame->setPrefix(tr("frame "));

    m_outTime->setToolTip(tr("Output time of the node"));
    m_sourceTime->setToolTip(tr("Source (input video) time of the node"));
    m_leftSpeed->setToolTip(tr("Replay speed of the segment left of the node (100 % = real time). "
                               "Changing it moves this node up or down."));
    m_rightSpeed->setToolTip(tr("Replay speed of the segment right of the node (100 % = real time). "
                                "Changing it moves the next node up or down."));

    m_fields = new QWidget();
    auto *grid = new QGridLayout(m_fields);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->addWidget(new QLabel(tr("Output")), 0, 0);
    grid->addWidget(m_outTime, 0, 1);
    grid->addWidget(m_outFrame, 0, 2);
    grid->addWidget(m_outRange, 0, 3);
    grid->addWidget(new QLabel(tr("Source")), 1, 0);
    grid->addWidget(m_sourceTime, 1, 1);
    grid->addWidget(m_sourceFrame, 1, 2);
    grid->addWidget(m_sourceRange, 1, 3);
    grid->addWidget(new QLabel(tr("Left segment")), 2, 0);
    grid->addWidget(m_leftSpeed, 2, 1);
    grid->addWidget(m_leftType, 2, 2);
    grid->addWidget(m_leftRange, 2, 3);
    grid->addWidget(new QLabel(tr("Right segment")), 3, 0);
    grid->addWidget(m_rightSpeed, 3, 1);
    grid->addWidget(m_rightType, 3, 2);
    grid->addWidget(m_rightRange, 3, 3);
    grid->setColumnStretch(3, 1);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_hint);
    layout->addWidget(m_fields);
    layout->addStretch(1);

    connect(m_outTime, &QDoubleSpinBox::valueChanged, this, &NodeDock::slotOutTimeChanged);
    connect(m_outFrame, &QDoubleSpinBox::valueChanged, this, &NodeDock::slotOutFrameChanged);
    connect(m_sourceTime, &QDoubleSpinBox::valueChanged, this, &NodeDock::slotSourceTimeChanged);
    connect(m_sourceFrame, &QDoubleSpinBox::valueChanged, this, &NodeDock::slotSourceFrameChanged);
    connect(m_leftSpeed, &QDoubleSpinBox::valueChanged, this, &NodeDock::slotLeftSpeedChanged);
    connect(m_rightSpeed, &QDoubleSpinBox::valueChanged, this, &NodeDock::slotRightSpeedChanged);
    connect(m_leftType, &QComboBox::currentIndexChanged, this, &NodeDock::slotLeftTypeChanged);
    connect(m_rightType, &QComboBox::currentIndexChanged, this, &NodeDock::slotRightTypeChanged);

    load(project);
}

void NodeDock::load(Project_sV *project)
{
    if (m_project != nullptr) {
        disconnect(m_project, nullptr, this, nullptr);
    }
    m_project = project;
    connect(m_project, &Project_sV::curveRestored, this, &NodeDock::slotRefresh);
    connect(m_project, &Project_sV::curveEdited, this, &NodeDock::slotRefresh);
    slotRefresh();
}

double NodeDock::outFps() const
{
    return m_project->preferences()->renderFPS().fps();
}

double NodeDock::sourceFps() const
{
    const Fps_sV *fps = m_project->frameSource()->fps();
    return fps != nullptr && fps->fps() > 0 ? fps->fps() : 1;
}

void NodeDock::setValue(QDoubleSpinBox *box, double min, double max, double value)
{
    box->setRange(min, max);
    box->setValue(value);
}

void NodeDock::slotRefresh()
{
    const NodeList_sV *nodes = m_project->nodes();
    int selected = 0;
    m_node = -1;
    for (int i = 0; i < nodes->size(); i++) {
        if (nodes->at(i).selected()) {
            selected++;
            m_node = i;
        }
    }
    if (selected != 1) {
        m_node = -1;
    }

    if (selected == 0) {
        m_hint->setText(tr("Select a node on the curve to edit it here."));
    } else if (selected > 1) {
        m_hint->setText(tr("%1 nodes selected. Select one node to edit it.").arg(selected));
    } else {
        m_hint->setText(tr("Node %1 of %2").arg(m_node+1).arg(nodes->size()));
    }
    m_fields->setEnabled(m_node >= 0);
    if (m_node < 0) {
        // Do not show values of a node that is no longer selected
        m_updating = true;
        for (QDoubleSpinBox *box : { m_outTime, m_outFrame, m_sourceTime, m_sourceFrame, m_leftSpeed, m_rightSpeed }) {
            box->setRange(0, 0);
            box->clear();
        }
        for (QLabel *label : { m_outRange, m_sourceRange, m_leftRange, m_rightRange }) {
            label->clear();
        }
        m_updating = false;
        return;
    }

    m_updating = true;
    const Node_sV &node = nodes->at(m_node);
    const double oFps = outFps();
    const double sFps = sourceFps();
    const QPair<qreal, qreal> xRange = nodes->xRange(m_node);

    // Values follow drags live (x() and y() include the unconfirmed move)
    setValue(m_outTime, xRange.first, xRange.second, node.x());
    setValue(m_outFrame, xRange.first*oFps, xRange.second*oFps, node.x()*oFps);
    setValue(m_sourceTime, 0, nodes->maxY(), node.y());
    setValue(m_sourceFrame, 0, nodes->maxY()*sFps, node.y()*sFps);
    if (m_node+1 < nodes->size()) {
        m_outRange->setText(tr("%1 – %2 s").arg(xRange.first, 0, 'f', 2).arg(xRange.second, 0, 'f', 2));
    } else {
        // The last node has no upper limit
        m_outRange->setText(tr("≥ %1 s").arg(xRange.first, 0, 'f', 2));
    }
    m_sourceRange->setText(tr("0 – %1 s").arg(nodes->maxY(), 0, 'f', 2));

    const bool hasLeft = m_node > 0;
    const bool hasRight = m_node+1 < nodes->size();
    m_leftSpeed->setEnabled(hasLeft);
    m_leftType->setEnabled(hasLeft);
    m_rightSpeed->setEnabled(hasRight);
    m_rightType->setEnabled(hasRight);
    if (hasLeft) {
        const QPair<qreal, qreal> range = nodes->speedRange(m_node-1);
        setValue(m_leftSpeed, 100*range.first, 100*range.second, 100*nodes->segmentSpeed(m_node-1));
        m_leftRange->setText(tr("%1 – %2 %").arg(100*range.first, 0, 'f', 1).arg(100*range.second, 0, 'f', 1));
        m_leftType->setCurrentIndex(node.leftCurveType() == CurveType_Bezier
                                    && nodes->at(m_node-1).rightCurveType() == CurveType_Bezier ? 1 : 0);
    } else {
        m_leftSpeed->clear();
        m_leftRange->clear();
    }
    if (hasRight) {
        const QPair<qreal, qreal> range = nodes->speedRange(m_node);
        setValue(m_rightSpeed, 100*range.first, 100*range.second, 100*nodes->segmentSpeed(m_node));
        m_rightRange->setText(tr("%1 – %2 %").arg(100*range.first, 0, 'f', 1).arg(100*range.second, 0, 'f', 1));
        m_rightType->setCurrentIndex(node.rightCurveType() == CurveType_Bezier
                                     && nodes->at(m_node+1).leftCurveType() == CurveType_Bezier ? 1 : 0);
    } else {
        m_rightSpeed->clear();
        m_rightRange->clear();
    }
    m_updating = false;
}

void NodeDock::setPosition(double x, double y)
{
    if (m_updating || m_node < 0) {
        return;
    }
    const CurveState_sV before = m_project->curveState();
    m_project->nodes()->setNodePosition(m_node, x, y);
    if (!m_project->pushCurveEdit(tr("Edit node"), before)) {
        slotRefresh();
    }
}

void NodeDock::setSpeed(int leftIndex, double percent)
{
    if (m_updating || m_node < 0) {
        return;
    }
    const CurveState_sV before = m_project->curveState();
    m_project->nodes()->setSegmentSpeed(leftIndex, percent/100);
    if (!m_project->pushCurveEdit(tr("Set segment speed"), before)) {
        slotRefresh();
    }
}

void NodeDock::setCurveType(int leftIndex, int comboIndex)
{
    if (m_updating || m_node < 0) {
        return;
    }
    const CurveState_sV before = m_project->curveState();
    m_project->nodes()->setSegmentCurveType(leftIndex, comboIndex == 1 ? CurveType_Bezier : CurveType_Linear);
    if (!m_project->pushCurveEdit(tr("Change curve type"), before)) {
        slotRefresh();
    }
}

// The other coordinate is taken from the node, not from its (rounded) field.
void NodeDock::slotOutTimeChanged(double seconds)
{
    if (m_node >= 0) { setPosition(seconds, m_project->nodes()->at(m_node).y()); }
}
void NodeDock::slotOutFrameChanged(double frame)
{
    if (m_node >= 0) { setPosition(frame / outFps(), m_project->nodes()->at(m_node).y()); }
}
void NodeDock::slotSourceTimeChanged(double seconds)
{
    if (m_node >= 0) { setPosition(m_project->nodes()->at(m_node).x(), seconds); }
}
void NodeDock::slotSourceFrameChanged(double frame)
{
    if (m_node >= 0) { setPosition(m_project->nodes()->at(m_node).x(), frame / sourceFps()); }
}
void NodeDock::slotLeftSpeedChanged(double percent)
{
    setSpeed(m_node-1, percent);
}
void NodeDock::slotRightSpeedChanged(double percent)
{
    setSpeed(m_node, percent);
}
void NodeDock::slotLeftTypeChanged(int index)
{
    setCurveType(m_node-1, index);
}
void NodeDock::slotRightTypeChanged(int index)
{
    setCurveType(m_node, index);
}
