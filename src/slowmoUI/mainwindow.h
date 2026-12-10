/*
slowmoUI is a user interface for slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "canvas.h"
#include "frameMonitor.h"
#include "renderPreview.h"
#include "playback.h"
#include "dialogues/flowExaminer.h"
#include "../project/project_sV.h"
#include "../libgui/combinedShortcuts.h"

namespace Ui {
    class PreviewLoader_sV;
class MainWindow;
}

#include <QMainWindow>
#include <QtCore/QMap>
#include <QtCore/QList>
#include <QtCore/QTime>
#include <QtCore/QThread>
#include <QSettings>
#include <QUndoGroup>

class Canvas;
class ProgressDialog;
class QProgressBar;
class QShortcut;
class QSignalMapper;
class QActionGroup;
class NodeDock;

namespace Ui {
    class MainWindow;
}

/// \todo Call flow editor from here
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(const QString& projectPath = QString(), QWidget *parent = 0);
    ~MainWindow();

    void displayHelp(QPainter &davinci) const;

protected slots:
    virtual void closeEvent(QCloseEvent *e);

private:
    enum ShortcutCommands {
        Quit,
        Abort,
        Abort_Selection,
        Delete_Node,
        Tool_Select,
        Tool_Move,
        Tag,
        Help,
        New,
        Open,
        Save_Same,
        Save_As
    };

    Ui::MainWindow *ui;
    QSettings m_settings;

    Project_sV *m_project;
    QString m_projectPath;

    Canvas *m_wCanvas;
    FrameMonitor *m_wInputMonitor;
    FrameMonitor *m_wCurveMonitor;
    QDockWidget *m_wInputMonitorDock;
    QDockWidget *m_wCurveMonitorDock;
    RenderPreview* m_wRenderPreview;
    QDockWidget *m_wRenderPreviewDock;
    NodeDock *m_wNodeDock;
    QDockWidget *m_wNodeDockDock;

    /// Undo history of the open project (one stack per project)
    QUndoGroup m_undoGroup;
    QAction *m_aSnapToFrames;
    QAction *m_aToolSelect;
    QAction *m_aToolMove;
    QActionGroup *m_toolGroup;

    /// File → Open Recent (spec 007, H6)
    QMenu *m_recentMenu = nullptr;
    void createRecentMenu();
    void updateRecentMenu();
    void addRecentProject(const QString &path);
    void openRecentProject(const QString &path);

    /// Loads the monitor frames off the UI thread (spec 007, H2); one per project, deleted before it
    PreviewLoader_sV *m_previewLoader = nullptr;
    void createPreviewLoader();
    /// Monitors explain what to do when the project has no video
    void updateMonitorHints();

    /// Timeline preview (spec 003 B14)
    Playback *m_playback;
    QAction *m_aPlay;
    QAction *m_aPlayFromStart;
    QAction *m_aSmoothPreview;
    void createPlayback();
    void updatePlayAction(bool playing);

    /// Progress of the preview (proxy) pass, in the status bar
    QProgressBar *m_previewProgress;
    ProgressDialog *m_renderProgressDialog;
    FlowExaminer *m_flowExaminer;


    CombinedShortcuts m_cs;

    QThread m_rendererThread;

    void createDockWindows();
    void createActions();
    void createEditMenu();
    
	void loadProject(QString path);
    void loadProject(Project_sV *project);
    /// Offers once per project to delete the cache folders of slowmoVideo ≤ 0.6 (spec 005)
    void askAboutOldCache();
    /// Tells once per project that the source has a variable frame rate (spec 004, R3)
    void notifyVariableFrameRate();
    void resetDialogs();
    void updateWindowTitle();
	bool okToContinue();
	
	private slots:
    void slotProjectWarning(const QString &message);
    void slotEditFlow(int frame);
    void slotShortcutUsed(int id);
    void slotShowRenderDialog();
    void slotShowPreferencesDialog();
    void slotShowProjectPreferencesDialog();
    void slotShowFlowExaminerDialog();
    void slotShowDebugWindow(bool set);
    void slotForwardInputPosition(qreal frame);
    void slotForwardCurveSrcPosition(qreal frame);

    void slotNewFrameSourceTask(const QString taskDescription, int taskSize);
    void slotFrameSourceTasksFinished();
    void slotFrameSourceProgress(int done);

    void slotRenderingAborted(QString message);

    void slotNewProject();
    void slotSaveProject(QString filename = "");
    void slotSaveProjectDialog();
    void slotLoadProjectDialog();

    void slotToggleHelp();
    void slotShowAboutDialog();
    void slotUpdateRenderPreview();

	void slotShowFlowEditWindow();
	
signals:
    void deleteNodes();
    void setMode(const Canvas::ToolMode mode);
    void abort(const Canvas::Abort abort);
    void addTag();
    void signalRendererContinue();

};

#endif // MAINWINDOW_H
