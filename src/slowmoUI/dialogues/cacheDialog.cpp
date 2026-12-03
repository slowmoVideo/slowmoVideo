/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "cacheDialog.h"

#include "project/abstractFlowSource_sV.h"
#include "project/abstractFrameSource_sV.h"
#include "project/cache_sV.h"
#include "project/cacheLocation_sV.h"
#include "project/diskCache_sV.h"
#include "project/project_sV.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

CacheDialog::CacheDialog(Project_sV *project, QWidget *parent) :
    QDialog(parent),
    m_project(project)
{
    setWindowTitle(tr("Cache — slowmoVideo"));
    auto *layout = new QVBoxLayout(this);
    auto *intro = new QLabel(tr("slowmoVideo keeps the preview video and frame index of each source, edited "
                                "optical flow and motion blur frames on disk, and decoded frames and optical "
                                "flow in memory. Everything except edited flow is made again when needed."), this);
    intro->setWordWrap(true);
    layout->addWidget(intro);

    auto *form = new QFormLayout();
    m_projectUsage = new QLabel(this);
    m_sourceUsage = new QLabel(this);
    m_totalUsage = new QLabel(this);
    m_memoryUsage = new QLabel(this);
    for (QLabel *label : {m_projectUsage, m_sourceUsage, m_totalUsage, m_memoryUsage}) {
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        label->setWordWrap(true);
    }
    form->addRow(tr("This project:"), m_projectUsage);
    form->addRow(tr("Its source:"), m_sourceUsage);
    form->addRow(tr("All projects and sources:"), m_totalUsage);
    form->addRow(tr("Memory:"), m_memoryUsage);
    layout->addLayout(form);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    QPushButton *clearProject = buttons->addButton(tr("Clear this project's cache"), QDialogButtonBox::ActionRole);
    QPushButton *clearAll = buttons->addButton(tr("Clear all"), QDialogButtonBox::ActionRole);
    clearAll->setToolTip(tr("Removes the cached data of all projects and sources, except the preview of the "
                            "video that is open."));
    connect(clearProject, &QPushButton::clicked, this, &CacheDialog::slotClearProject);
    connect(clearAll, &QPushButton::clicked, this, &CacheDialog::slotClearAll);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    slotUpdate();
    resize(560, sizeHint().height());
}

QString CacheDialog::formatBytes(qint64 bytes)
{
    return QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeSIFormat);
}

void CacheDialog::slotUpdate()
{
    const QDir projectDir = m_project->projectCacheDir();
    const qint64 project = CacheLocation_sV::diskUsage(projectDir.absolutePath());
    const qint64 edited = DiskCache_sV::editedFlowUsage(projectDir);
    m_projectUsage->setText(tr("%1, of which edited flow %2\n%3")
                            .arg(formatBytes(project), formatBytes(edited), projectDir.absolutePath()));

    const QString fingerprint = m_project->frameSource()->fingerprint();
    if (fingerprint.isEmpty()) {
        m_sourceUsage->setText(tr("none"));
    } else {
        const QDir sourceDir = m_project->sourceCacheDir();
        m_sourceUsage->setText(tr("%1 (frame index and preview)\n%2")
                               .arg(formatBytes(CacheLocation_sV::diskUsage(sourceDir.absolutePath())),
                                    sourceDir.absolutePath()));
    }

    m_totalUsage->setText(tr("%1 of %2 (budget in Preferences)\n%3")
                          .arg(formatBytes(CacheLocation_sV::diskUsage(CacheLocation_sV::root())),
                               formatBytes(DiskCache_sV::budget()), CacheLocation_sV::root()));

    const Cache_sV::Stats stats = Cache_sV::instance().stats();
    m_memoryUsage->setText(tr("%1 of %2 in %n entries", "", stats.entries)
                           .arg(formatBytes(stats.bytes), formatBytes(stats.budget)));
}

bool CacheDialog::askEditedFlow(qint64 bytes, bool *includingEditedFlow)
{
    *includingEditedFlow = false;
    if (bytes <= 0) {
        return true;
    }
    const QMessageBox::StandardButton answer = QMessageBox::question(
                this, tr("Edited optical flow"),
                tr("There is edited optical flow (%1). It cannot be made again. Delete it as well?")
                .arg(formatBytes(bytes)),
                QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::No);
    if (answer == QMessageBox::Cancel) {
        return false;
    }
    *includingEditedFlow = answer == QMessageBox::Yes;
    return true;
}

void CacheDialog::slotClearProject()
{
    bool includingEditedFlow;
    if (!askEditedFlow(DiskCache_sV::editedFlowUsage(m_project->projectCacheDir()), &includingEditedFlow)) {
        return;
    }
    DiskCache_sV::clearProject(m_project->projectCacheDir(), includingEditedFlow);
    m_project->flowSource()->clearFlowCache();
    slotUpdate();
}

void CacheDialog::slotClearAll()
{
    if (QMessageBox::question(this, tr("Clear all"),
                              tr("Remove the cached data of all projects and sources?"),
                              QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes) {
        return;
    }
    bool includingEditedFlow;
    if (!askEditedFlow(DiskCache_sV::editedFlowUsageAll(), &includingEditedFlow)) {
        return;
    }
    DiskCache_sV::clearAll(includingEditedFlow, m_project->frameSource()->fingerprint());
    Cache_sV::instance().clear();
    slotUpdate();
}
