#include "preferencesDialog.h"
#include "ui_preferencesDialog.h"

#include "lib/defs_sV.hpp"
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <sstream>

PreferencesDialog::PreferencesDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::PreferencesDialog)
{
    ui->setupUi(this);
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

}

PreferencesDialog::~PreferencesDialog()
{
    delete ui;
}

void PreferencesDialog::accept()
{
    // The ffmpeg program is no longer used (spec 004, 4b)
    m_settings.remove("binaries/ffmpeg");
    m_settings.setValue("canvas/newSegmentsBezier", m_newSegments->currentIndex() == 1);

    // Store the values right now
    m_settings.sync();
    QDialog::accept();
}
