#include "preferencesDialog.h"
#include "ui_preferencesDialog.h"

#include "project/flowSourceV3D_sV.h"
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
    ui->buildFlow->setText(m_settings.value("binaries/v3dFlowBuilder", "").toString());
    // Empty means automatic: bundled ffmpeg, then ffmpeg from the PATH.
    const QString ffmpegSetting = m_settings.value("binaries/ffmpeg").toString();
    ui->ffmpeg->setText(ffmpegSetting.contains('/') ? ffmpegSetting : QString());
    ui->ffmpeg->setPlaceholderText(tr("Automatic: %1").arg(AvconvInfo::ffmpegExecutable()));
    ui->buildFlow->setPlaceholderText(tr("Optional: location of slowmoFlowBuilder (V3D)"));

// TODO: qcombox box instead ?
    m_flowMethodGroup.addButton(ui->methodOCV,-1);
    m_flowMethodGroup.addButton(ui->methodV3D,-1);
    m_flowMethodGroup.addButton(ui->methodOCL,-1);
    m_flowMethodGroup.setExclusive(true);

    QString method = m_settings.value("preferences/flowMethod", "OpenCV-CPU").toString();
    qDebug() << "method is: " << method;
    int opencv_olc_supported = isOCLsupported();
    if (opencv_olc_supported)  {
      ui->methodOCL->setEnabled(true);
      // add OpenCL devices
      QList<QString> ocldevices = oclFillDevices();
        ui->ocl_device->addItems(ocldevices);
    }
    else {
        ui->methodOCL->setEnabled(false);
        ui->methodOCL->setToolTip(tr("Not available: this build of slowmoVideo has no OpenCL optical flow. "
                                     "The OpenCL module it used does not exist in OpenCV 4."));
        ui->ocl_device->setEnabled(false);
        ui->ocl_device->setToolTip(ui->methodOCL->toolTip());
    }
    ui->preferredOpenCVAlgo->clear();
    ui->preferredOpenCVAlgo->addItem(tr("Farneback"), QVariant(2));
    ui->preferredOpenCVAlgo->addItem(tr("Dual TVL1"), QVariant(3));
    int algo = m_settings.value("preferences/preferredOpenCVAlgo", 0).toInt();
    ui->preferredOpenCVAlgo->setCurrentIndex(algo);
    if ("V3D" == method) {
        ui->methodV3D->setChecked(true);
    } else if ("OpenCV-OCL" == method) {
        ui->methodOCL->setChecked(true);
        // restore selected device for OpenCL
        int dev = m_settings.value("preferences/oclDriver", 0).toInt();
        ui->ocl_device->setCurrentIndex(dev);
    } else {
        ui->methodOCV->setChecked(true);
    }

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
    connect(ui->bBuildFlow, SIGNAL(clicked()), this, SLOT(slotBrowseFlow()));
    connect(ui->buildFlow, SIGNAL(textChanged(QString)), this, SLOT(slotValidateFlowBinary()));
    connect(&m_flowMethodGroup, SIGNAL(idClicked(int)), this, SLOT(slotUpdateFlowMethod()));
    connect(ui->bFFmpeg, SIGNAL(clicked()), this, SLOT(slotBrowseFfmpeg()));

    if (!FlowSourceV3D_sV::validateFlowBinary(ui->buildFlow->text())) {
        FlowSourceV3D_sV::correctFlowBinaryLocation();
        ui->buildFlow->setText(m_settings.value("binaries/v3dFlowBuilder", "").toString());
    }
    slotValidateFlowBinary();
}

PreferencesDialog::~PreferencesDialog()
{
    delete ui;
}

void PreferencesDialog::accept()
{
    // V3D binary location
    if (FlowSourceV3D_sV::validateFlowBinary(ui->buildFlow->text())) {
        m_settings.setValue("binaries/v3dFlowBuilder", ui->buildFlow->text());
    }

    // Flow method
    QString method("OpenCV-CPU");
    if (ui->methodV3D->isChecked()) {
        method = "V3D";
    }
    else if (ui->methodOCL->isChecked()) {
        method = "OpenCV-OCL";
        int dev = ui->ocl_device->currentIndex();
        qDebug() << "OpenCV-OCL driver choosen is: " << dev;
        m_settings.setValue("preferences/oclDriver", dev);
    }
    int algo = ui->preferredOpenCVAlgo->currentIndex();
    m_settings.setValue("preferences/preferredOpenCVAlgo", algo);

    qDebug() << "saving method: " << method;
    m_settings.setValue("preferences/flowMethod", method);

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

void PreferencesDialog::slotUpdateFlowMethod()
{
}

void PreferencesDialog::slotUpdateFfmpeg()
{
    m_settings.setValue("binaries/ffmpeg", ui->ffmpeg->text());
}

void PreferencesDialog::slotValidateFlowBinary()
{
    if (FlowSourceV3D_sV::validateFlowBinary(ui->buildFlow->text())) {
        ui->buildFlow->setStyleSheet(QString("QLineEdit { background-color: %1; }").arg(Colours_sV::colOk.name()));
        ui->methodV3D->setEnabled(true);
        ui->methodV3D->setToolTip(QString());
    } else if (ui->buildFlow->text().isEmpty()) {
        // V3D is optional; no binary is not an error.
        ui->buildFlow->setStyleSheet(QString());
        ui->methodV3D->setEnabled(false);
        ui->methodV3D->setToolTip(tr("Optional: set the location of the V3D flowBuilder binary to use V3D."));
    } else {
        ui->buildFlow->setStyleSheet(QString("QLineEdit { background-color: %1; }").arg(Colours_sV::colBad.name()));
        ui->methodV3D->setEnabled(false);
        ui->methodV3D->setToolTip(tr("%1 is not a working flowBuilder binary.").arg(ui->buildFlow->text()));
        //ui->methodOCV->setChecked(true);
    }
}

void PreferencesDialog::slotBrowseFlow()
{
    QFileDialog dialog;
    dialog.setAcceptMode(QFileDialog::AcceptOpen);
    dialog.setFileMode(QFileDialog::ExistingFile);
    dialog.setDirectory(QFileInfo(ui->buildFlow->text()).absolutePath());
    if (dialog.exec() == QDialog::Accepted) {
        ui->buildFlow->setText(dialog.selectedFiles().at(0));
        slotValidateFlowBinary();
    }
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

int PreferencesDialog::isOCLsupported()
{
#ifdef HAVE_OPENCV_OCL
    return true;
#else
    return false;
#endif
}

QList<QString> PreferencesDialog::oclFillDevices(void)
{
    QList<QString> device_list;
#ifdef HAVE_OPENCV_OCL
    using namespace cv::ocl;
    PlatformsInfo platform_infos;
    getOpenCLPlatforms(platform_infos);
    for (unsigned int i = 0; i < platform_infos.size(); i++) {
        const PlatformInfo *pi = platform_infos[i];
        for (unsigned int j = 0; j < pi->devices.size(); j++) {
            const DeviceInfo *di = pi->devices[j];
            QString device = QString::fromStdString(di->deviceName);
            device_list << device;
        }
    }
#endif
    return device_list;
}
