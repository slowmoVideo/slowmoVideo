#include "preferencesDialog.h"
#include "../toolTips.h"
#include "ui_preferencesDialog.h"

#include "lib/defs_sV.hpp"
#include "project/cache_sV.h"
#include "project/cacheLocation_sV.h"
#include "project/diskCache_sV.h"
#include <QSpinBox>
#include <QDoubleSpinBox>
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

    {
        // Cache budgets (spec 005, Q3)
        auto *group = new QGroupBox(tr("Cache"), this);
        auto *form = new QFormLayout(group);
        m_memoryPercent = new QSpinBox(group);
        m_memoryPercent->setRange(5, 75);
        m_memoryPercent->setSuffix(tr(" % of the RAM"));
        m_memoryPercent->setValue(Cache_sV::memoryBudgetPercent());
        const qint64 ram = Cache_sV::totalRam();
        m_memoryPercent->setToolTip(tr("Decoded frames and optical flow kept in memory; more avoids computing optical "
                                       "flow twice in long renders. Default: 25 %. Installed RAM: %1.")
                                    .arg(QLocale().formattedDataSize(ram, 1, QLocale::DataSizeIecFormat)));
        form->addRow(tr("Memory:"), m_memoryPercent);
        m_diskGiB = new QDoubleSpinBox(group);
        m_diskGiB->setDecimals(1);   // same format as the cache view, e.g. 5.0 GiB
        m_diskGiB->setRange(1, 10000);
        m_diskGiB->setSuffix(tr(" GiB"));
        m_diskGiB->setValue(DiskCache_sV::budgetGiB());
        m_diskGiB->setToolTip(tr("Preview videos and frame indexes in %1. Least recently used "
                                 "data is removed when the cache is larger; edited optical flow is always kept. "
                                 "Default: 20 GiB.")
                              .arg(CacheLocation_sV::root()));
        form->addRow(tr("Disk:"), m_diskGiB);
        ui->verticalLayout_2->insertWidget(ui->verticalLayout_2->count()-2, group);
    }

    wrapToolTips(this);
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
    Cache_sV::setMemoryBudgetPercent(m_memoryPercent->value());
    DiskCache_sV::setBudgetGiB(m_diskGiB->value());

    // Store the values right now
    m_settings.sync();
    QDialog::accept();
}
