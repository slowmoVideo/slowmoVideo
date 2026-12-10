#ifndef PROJECTPREFERENCESDIALOG_H
#define PROJECTPREFERENCESDIALOG_H

#include <QDialog>
#include "project/projectPreferences_sV.h"

class Project_sV;

namespace Ui {
    class ProjectPreferencesDialog;
}

class ProjectPreferencesDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ProjectPreferencesDialog(Project_sV *project, QWidget *parent = 0);
    ~ProjectPreferencesDialog();

    /// True if accepting the dialog moved the project cache
    bool cacheLocationChanged() const { return m_cacheLocationChanged; }

protected:
    void accept();

private:
    Ui::ProjectPreferencesDialog *ui;
    Project_sV *m_project;
    ProjectPreferences_sV *m_projectPrefs;
    bool m_cacheLocationChanged;

private slots:
    void slotCheckFPS();
    void slotUpdateCacheLocation();
};

#endif // PROJECTPREFERENCESDIALOG_H
