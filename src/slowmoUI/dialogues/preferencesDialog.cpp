#include "preferencesDialog.h"
#include "ui_preferencesDialog.h"

#include "lib/defs_sV.hpp"
#include "lib/avconvInfo_sV.h"
#include <QtCore/QProcess>
#include <QFileDialog>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <sstream>

PreferencesDialog::PreferencesDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::PreferencesDialog)
{
    ui->setupUi(this);
    // Empty means automatic: bundled ffmpeg, then ffmpeg from the PATH.
    const QString ffmpegSetting = m_settings.value("binaries/ffmpeg").toString();
    ui->ffmpeg->setText(ffmpegSetting.contains('/') ? ffmpegSetting : QString());
    ui->ffmpeg->setPlaceholderText(tr("Automatic: %1").arg(AvconvInfo::ffmpegExecutable()));

#if 0
    // TODO: remove
    // state of threading
    bool precalc = m_settings.value("preferences/precalcFlow", true).toBool();
    if (precalc)
        ui->precalcFlow->setChecked(true);
    else
        ui->precalcFlow->setChecked(false);
#endif

    {
        // Curve editing
        auto *group = new QGroupBox(tr("Curve editing"), this);
        auto *form = new QFormLayout(group);
        m_newSegments = new QComboBox(group);
        m_newSegments->addItem(tr("Linear"));
        m_newSegments->addItem(tr("Bézier (curved)"));
        m_newSegments->setToolTip(tr("Curve type of the segments next to a newly added node. "
                                     "Existing segments can be changed in their context menu or in the Node dock."));
        m_newSegments->setCurrentIndex(m_settings.value("canvas/newSegmentsBezier", false).toBool() ? 1 : 0);
        form->addRow(tr("New segments:"), m_newSegments);
        // Before the spacer and the buttons
        ui->verticalLayout_2->insertWidget(ui->verticalLayout_2->count()-2, group);
    }

    connect(ui->bOk, SIGNAL(clicked()), this, SLOT(accept()));
    connect(ui->bCancel, SIGNAL(clicked()), this, SLOT(reject()));
    connect(ui->bFFmpeg, SIGNAL(clicked()), this, SLOT(slotBrowseFfmpeg()));

}

PreferencesDialog::~PreferencesDialog()
{
    delete ui;
}

void PreferencesDialog::accept()
{
    // ffmpeg location
    if (ui->ffmpeg->text().trimmed().isEmpty()) {
        m_settings.remove("binaries/ffmpeg");
    } else if (AvconvInfo::testAvconvExecutable(ui->ffmpeg->text())) {
        m_settings.setValue("binaries/ffmpeg", ui->ffmpeg->text());
    } else {
        qDebug() << "Not a valid ffmpeg/avconv executable: " << ui->ffmpeg->text();
    }

    m_settings.setValue("canvas/newSegmentsBezier", m_newSegments->currentIndex() == 1);

    // Store the values right now
    m_settings.sync();
    QDialog::accept();
}

void PreferencesDialog::slotUpdateFfmpeg()
{
    m_settings.setValue("binaries/ffmpeg", ui->ffmpeg->text());
}

void PreferencesDialog::slotBrowseFfmpeg()
{
    QFileDialog dialog;
    dialog.setAcceptMode(QFileDialog::AcceptOpen);
    dialog.setFileMode(QFileDialog::ExistingFile);
    dialog.setDirectory(QFileInfo(ui->ffmpeg->text()).absolutePath());
    if (dialog.exec() == QDialog::Accepted) {
        ui->ffmpeg->setText(dialog.selectedFiles().at(0));
        //slotValidateFffmpegBinary();
    }
}
