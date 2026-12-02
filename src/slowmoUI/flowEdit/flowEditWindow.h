/*
The flow editor is a user interface for editing slowmoVideo's Optical Flow files.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef FLOWEDITWINDOW_H
#define FLOWEDITWINDOW_H

class FlowEditCanvas;
namespace Ui {
    class FlowEditWindow;
}


#include <QMainWindow>
#include <QtWidgets>
#include <QSettings>

#include "../libgui/combinedShortcuts.h"

/**
  \brief Flow editor: shows and edits optical flow files (.sVflow).

  A separate top-level window, so that it can be placed on another screen (#190).
  Opened from the main window or with `slowmoVideo flowedit [file]`.
  */
class FlowEditWindow : public QMainWindow
{
    Q_OBJECT

public:
    /// \param flowFile Flow file to show; if empty, the last file shown is opened again.
    explicit FlowEditWindow(const QString &flowFile = QString(), QWidget *parent = nullptr);
    ~FlowEditWindow();

    void loadFlow(QString filename);
    /// Folder where File → Open starts, e.g. the cache folder of the open project
    void setOpenDirectory(const QString &dir) { m_openDirectory = dir; }

    const CombinedShortcuts& shortcuts() const;

protected slots:
    void closeEvent(QCloseEvent *e);

private:
    enum Shortcuts {
        BOOST1, BOOST2, BOOST3, OPEN, SAVE, PREV, NEXT, HELP, QUIT
    };

    Ui::FlowEditWindow *ui;
    CombinedShortcuts m_cs;

    FlowEditCanvas *m_canvas;

    QSettings m_settings;
    QString m_lastFlowFile;
    QString m_openDirectory;

    void updateTitle();

    void amplify(float val);

    QString nextFilename(QString originalName, int shift) const;


private slots:
    void slotOpenFlow();
    void slotSaveFlow();

    void slotNextFile();
    void slotPrevFile();
    void slotChangeFile(int shift);

    void slotShortcutUsed(int id);
    void slotShowShortcuts();
};

#endif // FLOWEDITWINDOW_H
