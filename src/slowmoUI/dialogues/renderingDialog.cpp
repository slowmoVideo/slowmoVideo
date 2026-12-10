/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/
#include <algorithm>
#include "config.h"

#include "renderingDialog.h"
#include "../toolTips.h"
#include <QCheckBox>
#include "ui_renderingDialog.h"

#include "lib/defs_sV.hpp"
#include "project/motionBlur_sV.h"
#include "project/project_sV.h"
#include "project/projectPreferences_sV.h"
#include "project/renderTask_sV.h"
#include "project/renderRecord_sV.h"
#include "project/imagesRenderTarget_sV.h"
#include "project/abstractFlowSource_sV.h"

#include "project/exportVideoRenderTarget.h"
#include "media/mediaSink_sV.h"
#include "project/emptyFrameSource_sV.h"

#include <QBoxLayout>
#include <QButtonGroup>
#include <QLabel>
#include <QFileDialog>
#include <QSettings> // TODO: better
#include <QMessageBox>
#include <QApplication>
#include <QPushButton>
#include <QDir>

RenderingDialog::RenderingDialog(Project_sV *project, QWidget *parent) :
    QDialog(parent),
    ui(new Ui::RenderingDialog),
    m_project(project)
{
    ui->setupUi(this);

    // Render section
    m_sectionGroup = new QButtonGroup(this);
    m_sectionGroup->addButton(ui->radioFullProject);
    m_sectionGroup->addButton(ui->radioSection);
    m_sectionGroup->addButton(ui->radioTagSection);
    QString mode(m_project->preferences()->renderSectionMode());
    if (mode == "full") {
        ui->radioFullProject->setChecked(true);
    } else if (mode == "expr" || mode == "time") {
        ui->radioSection->setChecked(true);
    } else if (mode == "tags") {
        ui->radioTagSection->setChecked(true);
    } else {
        qDebug() << "Unknown render section mode: " << mode;
        Q_ASSERT(false);
    }

    // Motion blur
    ui->maxSamples->setValue(m_project->motionBlur()->maxSamples());
    ui->slowmoSamples->setValue(m_project->motionBlur()->slowmoSamples());
    m_blurGroup = new QButtonGroup(this);
    m_blurGroup->addButton(ui->radioBlurStacking);
    m_blurGroup->addButton(ui->radioBlurNearest);
    if (m_project->preferences()->renderMotionblurType() == MotionblurType_Stacking) {
        ui->radioBlurStacking->setChecked(true);
    } else {
        ui->radioBlurNearest->setChecked(true);
    }

    fillTagLists();

    // Output target type
    m_targetGroup = new QButtonGroup(this);
    m_targetGroup->addButton(ui->radioImages);
    m_targetGroup->addButton(ui->radioVideo);
    if (m_project->preferences()->renderTarget() == "images") {
        ui->radioImages->setChecked(true);
    } else {
        ui->radioVideo->setChecked(true);
    }

    // Output target files
    ui->imagesOutputDir->setText(m_project->preferences()->imagesOutputDir());
    ui->imagesFilenamePattern->setText(m_project->preferences()->imagesFilenamePattern());
    ui->videoOutputFile->setText(m_project->preferences()->videoFilename());
    for (MediaSink_sV::Preset preset : MediaSink_sV::presets()) {
        ui->vcodec->addItem(MediaSink_sV::presetName(preset), MediaSink_sV::presetId(preset));
    }
    ui->vcodec->setCurrentIndex(ui->vcodec->findData(
                                    MediaSink_sV::presetId(MediaSink_sV::presetFromId(m_project->preferences()->videoCodec()))));
    ui->codecOptions->setText(m_project->preferences()->videoCodecOptions());

    m_skipExisting = new QCheckBox(tr("Skip existing frames"), ui->groupImages);
    m_skipExisting->setToolTip(tr("Do not render frames whose image file already exists, e.g. to "
                                  "continue an interrupted render. Delete the files to render them again."));
    m_skipExisting->setChecked(m_project->preferences()->imagesSkipExisting());
    ui->groupImages->layout()->addWidget(m_skipExisting);
    m_sixteenBit = new QCheckBox(tr("16 bit per channel (PNG and TIFF)"), ui->groupImages);
    m_sixteenBit->setToolTip(tr("Keeps the precision of 10-bit sources and of interpolated frames "
                                "(no banding in gradients); the files are about twice as large. "
                                "Only PNG and TIFF; other formats are written with 8 bit."));
    m_sixteenBit->setChecked(m_project->preferences()->imagesSixteenBit());
    ui->groupImages->layout()->addWidget(m_sixteenBit);

    // FPS
    QString fps = QVariant(m_project->preferences()->renderFPS().fps()).toString();
    if (ui->cbFps->findText(fps) < 0 && fps.toFloat() > 0) {
        ui->cbFps->addItem(fps);
    }
    ui->cbFps->setCurrentIndex(ui->cbFps->findText(fps));

    // Output size
    ui->cbSize->addItem(tr("Original size"), QVariant(FrameSize_Orig));
    ui->cbSize->addItem(tr("Small"), QVariant(FrameSize_Small));
    ui->cbSize->setCurrentIndex(ui->cbSize->findData(QVariant(m_project->preferences()->renderFrameSize())));

    // Interpolation type
    for (InterpolationType type : { InterpolationType_Fast, InterpolationType_Blend, InterpolationType_Nearest }) {
        ui->cbInterpolation->addItem(toString(type), QVariant(type));
    }
    if (ui->cbInterpolation->findData(QVariant(m_project->preferences()->renderInterpolationType())) >= 0) {
        ui->cbInterpolation->setCurrentIndex(ui->cbInterpolation->findData(QVariant(m_project->preferences()->renderInterpolationType())));
    }

    // Every option explains what it does and when to change it (spec 003, B13)
    ui->radioFullProject->setToolTip(tr("Render the whole curve."));
    ui->radioTagSection->setToolTip(tr("Render from one output tag to another. Add tags with t t on the canvas."));
    ui->radioSection->setToolTip(tr("Render from one output time to another: seconds (12.5), "
                                     "f:<frame>, p:<percent>%, :start or :end."));
    ui->cbFps->setToolTip(tr("Frame rate of the rendered video: the rate it will be played at, usually 25 or 30. "
                             "Default: the source rate, or 30 fps for sources above 60 fps."));
    ui->cbSize->setItemText(0, tr("Original size (recommended)"));
    ui->cbSize->setItemText(1, tr("Small (quick test)"));
    ui->cbSize->setToolTip(tr("Small renders at the size of the preview frames, which is much faster; "
                              "use it to check a curve before the final render."));
    {
        QString fast = ui->cbInterpolation->itemText(0);
        fast = fast.endsWith(")") ? fast.chopped(1) + tr(", recommended)") : fast + tr(" (recommended)");
        ui->cbInterpolation->setItemText(0, fast);
    }
    ui->cbInterpolation->setToolTip(tr("How frames between two source frames are made; see the text below."));

    ui->label_9->setText(tr("Motion blur is added only to segments that have a shutter (right-click a segment "
                            "on the canvas → Set/edit shutter function). It makes fast motion look smooth when the "
                            "video plays faster than it was filmed."));
    ui->radioBlurStacking->setText(tr("Stacking (recommended): averages interpolated frames within the shutter time"));
    ui->radioBlurNearest->setText(tr("Nearest: no blur, the nearest source frame (quick test renders)"));
    ui->maxSamples->setToolTip(tr("Frames averaged per output frame when the video is sped up. More samples: smoother "
                                  "blur, slower rendering. Default 64; for 200 fps footage 8 to 16 are enough."));
    ui->slowmoSamples->setToolTip(tr("Frames averaged per output frame in slow motion (below 50 % speed). "
                                     "Default 16."));
    ui->label_6->setToolTip(ui->maxSamples->toolTip());
    ui->label_8->setToolTip(ui->slowmoSamples->toolTip());
    {
        auto *samplesNote = new QLabel(tr("More samples give smoother blur and take longer (each sample is an "
                                          "interpolated frame)."), ui->groupBox_2);
        samplesNote->setWordWrap(true);
        auto *layout = qobject_cast<QBoxLayout*>(ui->groupBox_2->layout());
        if (layout != nullptr) {
            layout->insertWidget(layout->indexOf(ui->radioBlurNearest), samplesNote);
        }
    }

    ui->radioVideo->setToolTip(tr("One video file (recommended)."));
    ui->radioImages->setToolTip(tr("One image file per frame, e.g. for editing in other programs."));
    ui->vcodec->setToolTip(tr("H.264 plays everywhere. HEVC makes smaller files. HEVC 10 bit and ProRes keep "
                              "the precision of 10-bit sources; ProRes is for editing. FFV1 is lossless (8 bit)."));
    ui->imagesFilenamePattern->setToolTip(tr("The extension selects the format: .png (lossless, 8 or 16 bit), "
                                             ".tif (8 or 16 bit), .jpg (small, 8 bit)."));
    ui->bSave->setToolTip(tr("Keep these settings in the project without rendering. "
                             "Save the project (Ctrl+S) to write them to the project file."));
    ui->bAbort->setToolTip(tr("Close without rendering; changes to the settings are discarded."));
    ui->bOk->setToolTip(tr("Render with these settings; they are kept in the project."));
    connect(ui->imagesFilenamePattern, &QLineEdit::textChanged, this, &RenderingDialog::slotUpdateSixteenBit);
    slotUpdateSixteenBit();
    wrapToolTips(this);

    connect(m_targetGroup, SIGNAL(idClicked(int)), this, SLOT(slotUpdateRenderTarget()));
    connect(m_sectionGroup, SIGNAL(idClicked(int)), this, SLOT(slotSectionModeChanged()));
    connect(ui->timeStart, SIGNAL(textChanged(QString)), this, SLOT(slotValidate()));
    connect(ui->timeEnd, SIGNAL(textChanged(QString)), this, SLOT(slotValidate()));

    connect(ui->cbStartTag, SIGNAL(currentIndexChanged(int)), this, SLOT(slotTagIndexChanged()));
    connect(ui->cbEndTag, SIGNAL(currentIndexChanged(int)), this, SLOT(slotTagIndexChanged()));

    connect(ui->bAbort, SIGNAL(clicked()), this, SLOT(reject()));
    connect(ui->bOk, SIGNAL(clicked()), this, SLOT(accept()));
    connect(ui->bSave, SIGNAL(clicked()), this, SLOT(slotSaveSettings()));

    connect(ui->cbFps, SIGNAL(editTextChanged(QString)), this, SLOT(slotValidate()));

    connect(ui->imagesOutputDir, SIGNAL(textChanged(QString)), this, SLOT(slotValidate()));
    connect(ui->imagesFilenamePattern, SIGNAL(textChanged(QString)), this, SLOT(slotValidate()));
    connect(ui->videoOutputFile, SIGNAL(textChanged(QString)), this, SLOT(slotValidate()));
    connect(ui->bImagesBrowseDir, SIGNAL(clicked()), this, SLOT(slotBrowseImagesDir()));
    connect(ui->bBrowseVideoOutputFile, SIGNAL(clicked()), this, SLOT(slotBrowseVideoFile()));
    connect(ui->vcodec, &QComboBox::currentIndexChanged, this, &RenderingDialog::slotCodecChanged);
    connect(ui->codecOptions, &QLineEdit::textChanged, this, &RenderingDialog::slotValidate);

    // Restore rendering start/end
    int index = ui->cbStartTag->findText(m_project->preferences()->renderStartTag());
    if (index >= 0) {
        ui->cbStartTag->setCurrentIndex(index);
    }
    index = ui->cbEndTag->findText(m_project->preferences()->renderEndTag());
    if (index >= 0) {
        ui->cbEndTag->setCurrentIndex(index);
    }
    if (m_project->preferences()->renderStartTime().length() > 0) {
        ui->timeStart->setText(m_project->preferences()->renderStartTime());
    }
    if (m_project->preferences()->renderEndTime().length() > 0) {
        ui->timeEnd->setText(m_project->preferences()->renderEndTime());
    }

    ui->timeStart->setPlaceholderText(QVariant(m_project->nodes()->startTime()).toString());
    ui->timeEnd->setPlaceholderText(QVariant(m_project->nodes()->endTime()).toString());


    slotUpdateRenderTarget();
    slotSectionModeChanged();
}

RenderingDialog::~RenderingDialog()
{
    delete m_targetGroup;
    delete ui;
}

RenderTask_sV* RenderingDialog::buildTask()
{
    if (!slotValidate()) {
        return NULL;
    }
    slotSaveSettings();

    ProjectPreferences_sV *prefs = m_project->preferences();

    // Same settings → same task as `slowmoVideo render <project>`
    RenderTask_sV *task = nullptr;
    try {
        task = RenderTask_sV::fromProjectPreferences(m_project);
    } catch (Error_sV &err) {
        QMessageBox::warning(this, tr("Cannot render"), err.message());
        return nullptr;
    }

    if (prefs->renderTarget() == "video" && QFile::exists(prefs->videoFilename())) {
        // An interrupted render into this file can be continued (spec 003 B15)
        QApplication::setOverrideCursor(Qt::WaitCursor);
        const RenderRecord_sV::Resume resume = RenderRecord_sV::resumeState(task);
        QApplication::restoreOverrideCursor();

        QMessageBox box(QMessageBox::Question, tr("slowmoVideo"), QString(), QMessageBox::NoButton, this);
        QPushButton *continueButton = nullptr;
        QPushButton *againButton;
        if (resume.possible) {
            box.setText(tr("The file %1 is from an earlier render that did not finish.")
                        .arg(QDir::toNativeSeparators(prefs->videoFilename())));
            box.setInformativeText(tr("Frames 1–%1 of %2 are done and can be kept.")
                                   .arg(resume.framesDone).arg(resume.framesTotal));
            continueButton = box.addButton(tr("Continue the earlier render"), QMessageBox::AcceptRole);
            againButton = box.addButton(tr("Start again"), QMessageBox::DestructiveRole);
        } else {
            box.setIcon(QMessageBox::Warning);
            box.setText(tr("The file %1 already exists.\nDo you want to overwrite it?")
                        .arg(QDir::toNativeSeparators(prefs->videoFilename())));
            if (!resume.reason.isEmpty()) {
                box.setInformativeText(resume.reason);
            }
            againButton = box.addButton(tr("Overwrite"), QMessageBox::DestructiveRole);
        }
        box.addButton(QMessageBox::Cancel);
        box.setDefaultButton(continueButton != nullptr ? continueButton : againButton);
        box.exec();
        if (continueButton != nullptr && box.clickedButton() == continueButton) {
            task->setResume(resume.framesDone);
        } else if (box.clickedButton() == againButton) {
            QFile::remove(prefs->videoFilename());
        } else {
            delete task;
            return nullptr;
        }
    }

    return task;
}

void RenderingDialog::fillTagLists()
{
    QList<Tag_sV> list;
    for (int i = 0; i < m_project->tags()->size(); i++) {
        if (m_project->tags()->at(i).axis() == TagAxis_Output
                && m_project->tags()->at(i).time() > m_project->nodes()->startTime()
                && m_project->tags()->at(i).time() < m_project->nodes()->endTime()) {
            list << m_project->tags()->at(i);
        }
    }
    std::sort(list.begin(), list.end());
    ui->cbStartTag->addItem(tr("<Start>"), QVariant(m_project->nodes()->startTime()));
    for (int i = 0; i < list.size(); i++) {
        ui->cbStartTag->addItem(list.at(i).description(), QVariant(list.at(i).time()));
        ui->cbEndTag->addItem(list.at(i).description(), QVariant(list.at(i).time()));
    }
    ui->cbEndTag->addItem(tr("<End>"), QVariant(m_project->nodes()->endTime()));
}

void RenderingDialog::slotSaveSettings()
{
    qDebug() << "RenderingDialog::slotSaveSettings()";

    const InterpolationType interpolation = (InterpolationType)ui->cbInterpolation->itemData(ui->cbInterpolation->currentIndex()).toInt();
    const FrameSize size = (FrameSize)ui->cbSize->itemData(ui->cbSize->currentIndex()).toInt();
    const QString imagesOutputDir = ui->imagesOutputDir->text();
    const QString imagesFilenamePattern = ui->imagesFilenamePattern->text();
    const float fps = ui->cbFps->currentText().toFloat();

    m_project->motionBlur()->setMaxSamples(ui->maxSamples->value());
    m_project->motionBlur()->setSlowmoSamples(ui->slowmoSamples->value());

    if (ui->radioBlurStacking->isChecked()) {
        m_project->preferences()->renderMotionblurType() = MotionblurType_Stacking;
    } else {
        m_project->preferences()->renderMotionblurType() = MotionblurType_Nearest;
    }

    QString mode;
    if (ui->radioFullProject->isChecked()) {
        mode = "full";
    } else if (ui->radioSection->isChecked()) {
        mode = "expr";
        m_project->preferences()->renderStartTime() = ui->timeStart->text();
        m_project->preferences()->renderEndTime() = ui->timeEnd->text();
    } else if (ui->radioTagSection->isChecked()) {
        mode = "tags";
        m_project->preferences()->renderStartTag() = ui->cbStartTag->currentText();
        m_project->preferences()->renderEndTag() = ui->cbEndTag->currentText();
    } else {
        qDebug() << "No section mode selected?";
        Q_ASSERT(false);
    }
    m_project->preferences()->renderSectionMode() = mode;
    m_project->preferences()->imagesOutputDir() = imagesOutputDir;
    m_project->preferences()->imagesFilenamePattern() = imagesFilenamePattern;
    m_project->preferences()->imagesSkipExisting() = m_skipExisting->isChecked();
    m_project->preferences()->imagesSixteenBit() = m_sixteenBit->isChecked();
    m_project->preferences()->videoFilename() = ui->videoOutputFile->text();
    m_project->preferences()->videoCodec() = ui->vcodec->currentData().toString();
    m_project->preferences()->videoCodecOptions() = ui->codecOptions->text().trimmed();
    m_project->preferences()->renderInterpolationType() = interpolation;
    m_project->preferences()->renderFrameSize() = size;
    m_project->preferences()->renderFPS() = fps;
    m_project->preferences()->renderTarget() = ui->radioImages->isChecked() ? "images" : "video";

    accept();
}

bool RenderingDialog::slotValidate()
{
    qDebug() << "RenderingDialog::slotValidate()";

    bool ok = true;

    float fps = ui->cbFps->currentText().toFloat(&ok);
    ok &= fps > 0;
    if (ok) {
        ui->cbFps->setStyleSheet(QString("QComboBox { background-color: %1; }").arg(Colours_sV::colOk.name()));
    } else {
        ui->cbFps->setStyleSheet(QString("QComboBox { background-color: %1; }").arg(Colours_sV::colBad.name()));
    }

    if (ui->radioImages->isChecked()) {
        if (ui->imagesFilenamePattern->text().contains("%1")) {
            ui->imagesFilenamePattern->setStyleSheet(QString("QLineEdit { background-color: %1; }").arg(Colours_sV::colOk.name()));
        } else {
            ok = false;
            ui->imagesFilenamePattern->setStyleSheet(QString("QLineEdit { background-color: %1; }").arg(Colours_sV::colBad.name()));
        }

        if (ui->imagesOutputDir->text().length() > 0) {
            ui->imagesOutputDir->setStyleSheet(QString("QLineEdit { background-color: %1; }").arg(Colours_sV::colOk.name()));
        } else {
            ok = false;
            ui->imagesOutputDir->setStyleSheet(QString("QLineEdit { background-color: %1; }").arg(Colours_sV::colBad.name()));
        }
    } else if (ui->radioVideo->isChecked()) {
        const MediaSink_sV::Preset preset = MediaSink_sV::presetFromId(ui->vcodec->currentData().toString());
        const QString file = ui->videoOutputFile->text();
        if (file.length() > 0 && MediaSink_sV::fitsContainer(preset, file)) {
            ui->videoOutputFile->setStyleSheet(QString("QLineEdit { background-color: %1; }").arg(Colours_sV::colOk.name()));
            ui->videoOutputFile->setToolTip(QString());
        } else {
            ok = false;
            ui->videoOutputFile->setStyleSheet(QString("QLineEdit { background-color: %1; }").arg(Colours_sV::colBad.name()));
            ui->videoOutputFile->setToolTip(file.isEmpty() ? QString()
                                            : tr("This file type cannot hold %1 video; use .%2.")
                                              .arg(MediaSink_sV::presetName(preset), MediaSink_sV::defaultExtension(preset)));
        }
        try {
            MediaSink_sV::parseOptions(ui->codecOptions->text());
            ui->codecOptions->setStyleSheet(QString());
            ui->codecOptions->setToolTip(tr("Encoder options on top of the preset, as key=value:key=value, e.g. crf=16:preset=slow"));
        } catch (Error_sV &err) {
            ok = false;
            ui->codecOptions->setStyleSheet(QString("QLineEdit { background-color: %1; }").arg(Colours_sV::colBad.name()));
            ui->codecOptions->setToolTip(err.message());
        }
    } else {
        Q_ASSERT(false);
    }

    if (ui->radioSection->isChecked()) {
        bool startOk = false;
        bool endOk = false;
        qreal timeStart = 0;
        qreal timeEnd = 0;
        QStringList messages;

        Fps_sV currentFps(ui->cbFps->currentText().toFloat());
        try {
            timeStart = m_project->toOutTime(ui->timeStart->text(), currentFps);
            startOk = true;
        } catch (Error_sV &err) {
            messages << err.message();
        }
        try {
            timeEnd = m_project->toOutTime(ui->timeEnd->text(), currentFps);
            endOk = true;
        } catch (Error_sV &err) {
            messages << err.message();
        }
        if (timeEnd <= timeStart) {
            endOk = false;
            messages << tr("Start time must be < end time!");
        }

        messages << tr("Rendering from %1 s to %2 s.").arg(timeStart).arg(timeEnd);
        ui->sectionMessage->setText(messages.join("\n"));

        ok &= startOk && endOk;

        if (!startOk) {
            ui->timeStart->setStyleSheet(QString("QLineEdit { background-color: %1; }").arg(Colours_sV::colBad.name()));
        } else {
            ui->timeStart->setStyleSheet(QString("QLineEdit { background-color: %1; }").arg(Colours_sV::colOk.name()));
        }
        if (!endOk) {
            ui->timeEnd->setStyleSheet(QString("QLineEdit { background-color: %1; }").arg(Colours_sV::colBad.name()));
        } else {
            ui->timeEnd->setStyleSheet(QString("QLineEdit { background-color: %1; }").arg(Colours_sV::colOk.name()));
        }
    }

    ok &= dynamic_cast<EmptyFrameSource_sV*>(m_project->frameSource()) == NULL;

    ok &= m_project->nodes()->size() >= 2;

    ui->bOk->setEnabled(ok);

    return ok;
}

void RenderingDialog::slotUpdateRenderTarget()
{
    ui->groupImages->setVisible(ui->radioImages->isChecked());
    ui->groupVideo->setVisible(ui->radioVideo->isChecked());
    slotValidate();
}

void RenderingDialog::slotBrowseImagesDir()
{
    QFileDialog dialog(this, tr("Output directory for rendered images"));
    dialog.setAcceptMode(QFileDialog::AcceptOpen);
    dialog.setFileMode(QFileDialog::Directory);
    dialog.setOption(QFileDialog::ShowDirsOnly, true);
    // Open in the current output folder, or the nearest one that exists
    QDir dir(ui->imagesOutputDir->text());
    while (!dir.exists() && dir.cdUp()) {}
    dialog.setDirectory(dir.absolutePath());
    if (dialog.exec() == QDialog::Accepted) {
        ui->imagesOutputDir->setText(dialog.selectedFiles().at(0));
    }
}

void RenderingDialog::slotCodecChanged()
{
    // Give the output file an extension whose container holds the codec
    const MediaSink_sV::Preset preset = MediaSink_sV::presetFromId(ui->vcodec->currentData().toString());
    const QString file = ui->videoOutputFile->text();
    if (!file.isEmpty() && !MediaSink_sV::fitsContainer(preset, file)) {
        const QFileInfo info(file);
        const QString base = info.suffix().isEmpty() ? file : file.left(file.length() - info.suffix().length() - 1);
        ui->videoOutputFile->setText(base + "." + MediaSink_sV::defaultExtension(preset));
    }
    slotValidate();
}

void RenderingDialog::slotBrowseVideoFile()
{
    QFileDialog dialog(this, tr("Output video file"));
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setFileMode(QFileDialog::AnyFile);
    // Open in the folder of the current output file, with its name selected
    const QFileInfo current(ui->videoOutputFile->text());
    dialog.setDirectory(current.absolutePath());
    dialog.selectFile(current.fileName());
    if (dialog.exec() == QDialog::Accepted) {
        ui->videoOutputFile->setText(dialog.selectedFiles().at(0));
    }
}

void RenderingDialog::slotSectionModeChanged()
{
    ui->timeStart->setVisible(ui->radioSection->isChecked());
    ui->timeEnd->setVisible(ui->radioSection->isChecked());
    ui->sectionMessage->setVisible(ui->radioSection->isChecked());
    ui->cbStartTag->setVisible(ui->radioTagSection->isChecked());
    ui->cbEndTag->setVisible(ui->radioTagSection->isChecked());
    ui->lblcTo->setVisible(ui->radioSection->isChecked() || ui->radioTagSection->isChecked());
    slotValidate();
}

void RenderingDialog::slotTagIndexChanged()
{
    if (QObject::sender() == ui->cbStartTag) {
        qDebug() << "Start tag";
        if (ui->cbEndTag->currentIndex() < ui->cbStartTag->currentIndex()) {
            ui->cbEndTag->setCurrentIndex(ui->cbStartTag->currentIndex());
        }
    } else {
        qDebug() << "End tag";
        if (ui->cbStartTag->currentIndex() > ui->cbEndTag->currentIndex()) {
            ui->cbStartTag->setCurrentIndex(ui->cbEndTag->currentIndex());
        }
    }
}

#if 0
void MainWindow::comboBox_Activated()
{
  std::cout << "Activated " << this->ui.comboBox->currentIndex() << std::endl;
}
#endif






void RenderingDialog::slotUpdateSixteenBit()
{
    // Only PNG and TIFF can hold 16 bit (F40)
    m_sixteenBit->setEnabled(ImagesRenderTarget_sV::supportsSixteenBit(ui->imagesFilenamePattern->text()));
}
