/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "shutterFunctionDialog.h"
#include "ui_shutterFunctionDialog.h"
#include "project/shutterFunction_sV.h"
#include "project/shutterFunctionList_sV.h"
#include "project/project_sV.h"
#include "project/projectPreferences_sV.h"
#include "project/shutterPreset_sV.h"
#include "project/abstractFrameSource_sV.h"
#include "project/nodeList_sV.h"
#include <QtGui/QPainter>
#include <QButtonGroup>
#include <QCheckBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QRadioButton>

QString ShutterFunctionDialog::emptyFunction("<None>");

/// \todo Icons
ShutterFunctionDialog::ShutterFunctionDialog(Project_sV *project, QWidget *parent) :
    QDialog(parent),
    ui(new Ui::ShutterFunctionDialog),
    m_currentFunction(NULL)
{
    ui->setupUi(this);
    buildPresetList();
    {
        // Diagram of the function's parameters, next to their description
        auto *diagram = new QLabel(ui->advanced);
        diagram->setPixmap(QPixmap(":/images/shutterFunc.png"));
        ui->horizontalLayout_5->addWidget(diagram);
    }

    ui->lblcHeader->setText(ShutterFunction_sV::templateHeader);
    ui->lblcFooter->setText(ShutterFunction_sV::templateFooter);

    connect(ui->bClose, SIGNAL(clicked()), this, SLOT(accept()));
    connect(ui->cbFunction, SIGNAL(currentIndexChanged(int)), this, SLOT(slotUpdateNode()));
    connect(ui->cbFunction, SIGNAL(currentIndexChanged(int)), this, SLOT(slotLoadSelectedFunction()));
    connect(ui->function, SIGNAL(textChanged()), this, SLOT(slotFunctionTextChanged()));
    connect(ui->bAdd, SIGNAL(clicked()), this, SLOT(slotAddFunction()));
    connect(ui->bRemove, SIGNAL(clicked()), this, SLOT(slotRemoveFunction()));

    connect(ui->bPrevSegment, SIGNAL(clicked()), this, SLOT(slotPrevSegment()));
    connect(ui->bNextSegment, SIGNAL(clicked()), this, SLOT(slotNextSegment()));

    loadProject(project);
    slotLoadSelectedFunction();
}

ShutterFunctionDialog::~ShutterFunctionDialog()
{
    delete ui;
}

void ShutterFunctionDialog::loadProject(Project_sV *project)
{
    qDebug() << "loadProject();";
    m_project = project;
    ui->cbFunction->blockSignals(true);
    ui->cbFunction->clear();
    ui->cbFunction->addItem(emptyFunction);
    for (int i = 0; i < project->shutterFunctions()->size(); i++) {
        ui->cbFunction->addItem(m_project->shutterFunctions()->at(i)->id());
    }
    ui->cbFunction->blockSignals(false);
    setSegment(0);
}

void ShutterFunctionDialog::paintEvent(QPaintEvent *e)
{
    QDialog::paintEvent(e);
}

void ShutterFunctionDialog::closeEvent(QCloseEvent *e)
{
    m_project->nodes()->segments()->unselectAll();
    parentWidget()->repaint();
    QDialog::closeEvent(e);
}

void ShutterFunctionDialog::slotNodesUpdated()
{
    qDebug() << "slotNodesUpdated();";
    if (m_segment+1 >= m_project->nodes()->size() && m_project->nodes()->size() >= 2) {
        setSegment(m_project->nodes()->size()-2);
    } else {
        setSegment(m_segment);
    }
}

void ShutterFunctionDialog::setSegment(int segment)
{
    qDebug() << "setSegment(" << segment << ");";
    m_segment = segment;
    ui->lblSegmentNumber->setText(tr("Segment %1 (total number: %2)")
                                  .arg(m_segment).arg(m_project->nodes()->size()-1));

    // Enable/disable buttons
    ui->bPrevSegment->setEnabled(m_segment > 0);
    ui->bNextSegment->setEnabled(m_segment+1 < m_project->nodes()->size()-1);


    // Update the curve parameters for this segment
    if (m_project->nodes()->size() >= 2) {
        const Node_sV *leftNode = &m_project->nodes()->at(m_segment);
        const Node_sV *rightNode = &m_project->nodes()->at(m_segment+1);
        const float fps = m_project->preferences()->renderFPS().fps();
        const float sourceFps = m_project->frameSource()->fps()->fps();
        ui->shutterCurve->updateValues(
                    leftNode->y() * sourceFps,
                    1.0/fps * (rightNode->y()-leftNode->y()) / (rightNode->x()-leftNode->x()), // dy = dx * /\y / /\x
                    fps, sourceFps);

        Q_ASSERT(m_segment+1 < m_project->nodes()->size());
    } else {
        qDebug() << "Less than 2 nodes!";
    }

    // Select function in the dropdown
    if (m_project->nodes()->size() >= 2) {
        const Node_sV *node = &m_project->nodes()->at(m_segment);
        QString id = node->shutterFunctionID();
        qDebug() << "Shutter function ID of node " << node << " is " << id;
        if (id.length() == 0) {
            ui->cbFunction->setCurrentIndex(ui->cbFunction->findText(emptyFunction));
        } else {
            int pos = ui->cbFunction->findText(id);
            Q_ASSERT(pos >= 0);
            ui->cbFunction->setCurrentIndex(pos);
        }
        showPresetOf(id);
    }

    m_project->nodes()->segments()->unselectAll();
    (*m_project->nodes()->segments())[m_segment].select();
    parentWidget()->repaint();

    Q_ASSERT(m_segment >= 0);
}

void ShutterFunctionDialog::slotUpdateNode()
{
    qDebug() << "slotUpdateNode();";
    if (m_project->nodes()->size() >= 2) {
        Q_ASSERT(m_segment+1 < m_project->nodes()->size());
        QString id = ui->cbFunction->currentText();
        if (id == emptyFunction) {
            id = "";
        }
        const CurveState_sV before = m_project->curveState();
        Node_sV *node = &(*m_project->nodes())[m_segment];
        node->setShutterFunctionID(id);
        m_project->pushCurveEdit(tr("Set shutter function"), before);
        showPresetOf(id);
        qDebug() << "Shutter function ID of node " << node << "set to " << id;
    }
}

void ShutterFunctionDialog::slotFunctionTextChanged()
{
    qDebug() << "slotUpdateFunctionCode();";
    if (m_currentFunction != NULL) {
        ui->function->setEnabled(true);
        m_currentFunction->updateFunction(ui->function->toPlainText());
        ui->shutterCurve->slotDisplayFunction(ui->function->toPlainText());
    }
    else {
        ui->function->setEnabled(false);
        ui->shutterCurve->slotDisplayFunction("return 0;");
    }
}

void ShutterFunctionDialog::slotLoadSelectedFunction()
{
    QString id = ui->cbFunction->currentText();
    if (id == emptyFunction) {
        id = "";
        m_currentFunction = NULL;
        ui->function->setPlainText("return 0;");
    } else {
        m_currentFunction = m_project->shutterFunctions()->function(id);
        ui->function->setPlainText(m_currentFunction->function());
    }
    // A segment takes its function from its left node; the last node starts no segment (F28)
    int count = 0;
    for (int i = 0; i + 1 < m_project->nodes()->size(); i++) {
        if (m_project->nodes()->at(i).shutterFunctionID() == id) {
            count++;
        }
    }
    ui->lblUsage->setVisible(!id.isEmpty());
    ui->lblUsage->setText(count == 1 ? tr("Used by 1 segment") : tr("Used by %1 segments").arg(count));

}

void ShutterFunctionDialog::slotAddFunction()
{
    ShutterFunction_sV *fun = m_project->shutterFunctions()->addFunction(ShutterFunction_sV(), true);
    if (fun != NULL) {
        ui->cbFunction->addItem(fun->id());
        ui->cbFunction->setCurrentIndex(ui->cbFunction->findText(fun->id()));
    } else {
        qDebug() << "Could not add new function.";
        Q_ASSERT(false);
    }
}

void ShutterFunctionDialog::slotRemoveFunction()
{
    if (ui->cbFunction->currentText() != emptyFunction) {
        bool ok = m_project->shutterFunctions()->removeFunction(ui->cbFunction->currentText());
        int index = ui->cbFunction->currentIndex();
        ui->cbFunction->setCurrentIndex(ui->cbFunction->findText(emptyFunction));
        ui->cbFunction->removeItem(index);
        Q_ASSERT(ok);
    }
}

void ShutterFunctionDialog::buildPresetList()
{
    auto *group = new QGroupBox(tr("Motion blur of this segment"), this);
    auto *grid = new QGridLayout(group);
    m_presets = new QButtonGroup(this);
    QList<ShutterPreset_sV::Preset> presets = ShutterPreset_sV::presets();
    presets << ShutterPreset_sV::Custom;
    int row = 0;
    for (ShutterPreset_sV::Preset preset : presets) {
        auto *button = new QRadioButton(ShutterPreset_sV::name(preset), group);
        m_presets->addButton(button, int(preset));
        grid->addWidget(button, row, 0);
        if (preset != ShutterPreset_sV::Custom) {
            auto *plot = new QLabel(group);
            plot->setPixmap(presetPlot(preset, QSize(96, 28)));
            plot->setToolTip(tr("Weight over two frame intervals; the dashed line is the next output frame."));
            grid->addWidget(plot, row, 1);
        }
        auto *text = new QLabel(ShutterPreset_sV::description(preset), group);
        text->setWordWrap(true);
        grid->addWidget(text, row, 2);
        row++;
    }
    auto *note = new QLabel(tr("Motion blur makes fast motion look smooth when the video plays faster than "
                               "it was filmed; the render settings choose how it is computed."), group);
    note->setWordWrap(true);
    grid->addWidget(note, row++, 0, 1, 3);
    m_advancedToggle = new QCheckBox(tr("Advanced: edit the shutter function (JavaScript)"), group);
    grid->addWidget(m_advancedToggle, row, 0, 1, 3);
    grid->setColumnStretch(2, 1);
    ui->verticalLayout_3->insertWidget(1, group);

    connect(m_presets, &QButtonGroup::idClicked, this, &ShutterFunctionDialog::slotPresetChosen);
    connect(m_advancedToggle, &QCheckBox::toggled, this, &ShutterFunctionDialog::slotShowAdvanced);
    slotShowAdvanced(false);
}

QPixmap ShutterFunctionDialog::presetPlot(int preset, QSize size)
{
    QPixmap pixmap(size);
    pixmap.fill(Qt::white);
    QPainter p(&pixmap);
    const int w = size.width(), h = size.height();
    const int samples = w - 2;
    const QVector<float> weights = ShutterPreset_sV::weightsOverInterval(ShutterPreset_sV::Preset(preset), samples, 2);
    p.setPen(QColor(70, 110, 200));
    for (int i = 0; i < samples; i++) {
        const int top = int((h - 2) * (1 - weights.at(i)));
        if (weights.at(i) > 0) {
            p.drawLine(1 + i, h - 2, 1 + i, 1 + top);
        }
    }
    p.setPen(QPen(Qt::gray, 1, Qt::DashLine));
    p.drawLine(w / 2, 0, w / 2, h);
    p.setPen(Qt::gray);
    p.drawRect(0, 0, w - 1, h - 1);
    return pixmap;
}

void ShutterFunctionDialog::showPresetOf(const QString &functionId)
{
    ShutterPreset_sV::Preset preset = ShutterPreset_sV::Off;
    if (!functionId.isEmpty()) {
        ShutterFunction_sV *fun = m_project->shutterFunctions()->function(functionId);
        preset = fun != nullptr ? ShutterPreset_sV::fromCode(fun->function()) : ShutterPreset_sV::Custom;
    }
    if (QAbstractButton *button = m_presets->button(int(preset))) {
        button->setChecked(true);
    }
    if (preset == ShutterPreset_sV::Custom && !m_advancedToggle->isChecked()) {
        m_advancedToggle->setChecked(true);
    }
}

void ShutterFunctionDialog::slotPresetChosen(int preset)
{
    const ShutterPreset_sV::Preset p = ShutterPreset_sV::Preset(preset);
    if (p == ShutterPreset_sV::Off) {
        ui->cbFunction->setCurrentIndex(ui->cbFunction->findText(emptyFunction));
    } else if (p == ShutterPreset_sV::Custom) {
        m_advancedToggle->setChecked(true);
        const QString current = ui->cbFunction->currentText();
        ShutterFunction_sV *fun = m_project->shutterFunctions()->function(current);
        if (current == emptyFunction || fun == nullptr || ShutterPreset_sV::fromCode(fun->function()) != ShutterPreset_sV::Custom) {
            slotAddFunction();
        }
    } else {
        ShutterFunction_sV *fun = m_project->shutterFunctions()->presetFunction(
                    p, m_project->frameSource()->fps()->fps());
        if (fun == nullptr) {
            return;
        }
        if (ui->cbFunction->findText(fun->id()) < 0) {
            ui->cbFunction->addItem(fun->id());
        }
        ui->cbFunction->setCurrentIndex(ui->cbFunction->findText(fun->id()));
    }
}

void ShutterFunctionDialog::slotShowAdvanced(bool show)
{
    ui->advanced->setVisible(show);
    adjustSize();
}

void ShutterFunctionDialog::slotPrevSegment()
{
    qDebug() << "slotPrevSegment();";
    setSegment(m_segment-1);
}

void ShutterFunctionDialog::slotNextSegment()
{
    qDebug() << "slotNextSegment();";
    setSegment(m_segment+1);
}

