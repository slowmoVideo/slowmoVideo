#include "projectPreferencesDialog.h"
#include "ui_projectPreferencesDialog.h"

#include "lib/defs_sV.hpp"
#include "project/project_sV.h"
#include "project/cacheLocation_sV.h"

#include <QApplication>

#include <QMessageBox>

ProjectPreferencesDialog::ProjectPreferencesDialog(Project_sV *project, QWidget *parent) :
    QDialog(parent),
    ui(new Ui::ProjectPreferencesDialog),
    m_project(project),
    m_projectPrefs(project->preferences()),
    m_cacheLocationChanged(false)
{
    ui->setupUi(this);
    const QString fpsTip = tr("<p>Frame rate of the output frame numbers shown on the canvas, e.g. 30/1 or "
                              "30000/1001. Display only: the render frame rate is set in the render dialog.</p>");
    ui->lCanvas_xAxisFPS->setToolTip(fpsTip);
    ui->canvas_xAxisFPS->setToolTip(fpsTip);
    ui->cacheNextToProject->setToolTip(tr("<p>Keeps edited optical flow in a folder next to the project file "
                                          "instead of the cache folder, so it moves with the project.</p>"));
    ui->canvas_xAxisFPS->setText(m_projectPrefs->canvas_xAxisFPS().toString());
    ui->cacheNextToProject->setChecked(m_project->cacheNextToProject());
    ui->cacheNextToProject->setEnabled(!m_project->projectFilename().isEmpty());
    slotUpdateCacheLocation();

    connect(ui->canvas_xAxisFPS, SIGNAL(textChanged(QString)), this, SLOT(slotCheckFPS()));
    connect(ui->cacheNextToProject, &QCheckBox::toggled, this, &ProjectPreferencesDialog::slotUpdateCacheLocation);
}
ProjectPreferencesDialog::~ProjectPreferencesDialog()
{
    delete ui;
}

void ProjectPreferencesDialog::accept()
{
    try {
        Fps_sV fps(ui->canvas_xAxisFPS->text());
        m_projectPrefs->canvas_xAxisFPS().num = fps.num;
        m_projectPrefs->canvas_xAxisFPS().den = fps.den;
    } catch (Error_sV &err) {}

    if (ui->cacheNextToProject->isChecked() != m_project->cacheNextToProject()) {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        const bool moved = m_project->setCacheNextToProject(ui->cacheNextToProject->isChecked());
        QApplication::restoreOverrideCursor();
        m_cacheLocationChanged = true;
        if (!moved) {
            QMessageBox::warning(this, tr("Project cache"),
                                 tr("The project cache could not be moved completely to %1. "
                                    "Missing flow will be computed again.")
                                 .arg(QDir::toNativeSeparators(m_project->projectCacheDir().absolutePath())));
        }
    }
    QDialog::accept();
}

void ProjectPreferencesDialog::slotUpdateCacheLocation()
{
    const QDir dir = CacheLocation_sV::projectDir(m_project->projectId(), m_project->projectFilename(),
                                                  ui->cacheNextToProject->isChecked());
    ui->cacheLocation->setText(tr("Edited optical flow of this project: %1")
                               .arg(QDir::toNativeSeparators(dir.absolutePath())));
}

void ProjectPreferencesDialog::slotCheckFPS()
{
    try {
        Fps_sV fps(ui->canvas_xAxisFPS->text());
        ui->canvas_xAxisFPS->setStyleSheet(QString("QLineEdit { background-color: %1; }").arg(Colours_sV::colOk.name()));
        fps.den = fps.num; // Just to hopefully avoid the fps being optimized out
    } catch (Error_sV &err) {
        ui->canvas_xAxisFPS->setStyleSheet(QString("QLineEdit { background-color: %1; }").arg(Colours_sV::colBad.name()));
    }
}

