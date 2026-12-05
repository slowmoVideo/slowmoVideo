#ifndef PREFERENCESDIALOG_H
#define PREFERENCESDIALOG_H

#include <QDialog>
#include <QtCore/QSettings>

class QComboBox;
class QSpinBox;
class QDoubleSpinBox;

namespace Ui {
    class PreferencesDialog;
}

class PreferencesDialog : public QDialog
{
    Q_OBJECT

public:
    explicit PreferencesDialog(QWidget *parent = 0);
    ~PreferencesDialog();

protected slots:
    void accept();

private:
    Ui::PreferencesDialog *ui;
    QSettings m_settings;
    QComboBox *m_newSegments; ///< Curve type of new segments (linear or Bézier, #2)
    QSpinBox *m_memoryPercent;
    QDoubleSpinBox *m_diskGiB;

};

#endif // PREFERENCESDIALOG_H
