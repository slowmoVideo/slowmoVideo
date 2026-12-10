/*
slowmoUI is a user interface for slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include <QtCore>
#include <QPointer>
#include <QObject>
#include <QDockWidget>
#include <QDebug>
#include <QMessageBox>
#include <QPushButton>
#include <QProgressBar>
#include <QStatusBar>
#include <QStyle>

#include <QDir>
#include <QFileDialog>

#include <QShortcut>
#include <QSignalMapper>
#include <QTime>
#include <QFuture>

#include <QPainter>
#include <QActionGroup>
#include <QMenuBar>
#include <QUndoStack>

#include <functional>

#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "nodeDock.h"
#include "newProjectDialog.h"
#include "progressDialog.h"
#include "renderingDialog.h"
#include "projectPreferencesDialog.h"
#include "dialogues/cacheDialog.h"
#include "preferencesDialog.h"
#include "aboutDialog.h"

#include "lib/defs_sV.hpp"
#include "project/abstractFlowSource_sV.h"
#include "project/renderTask_sV.h"
#include "project/xmlProjectRW_sV.h"
#include "project/abstractFrameSource_sV.h"
#include "project/projectPreferences_sV.h"
#include "project/cacheLocation_sV.h"
#include "project/videoFrameSource_sV.h"
#include "project/previewLoader_sV.h"
#include "project/recentProjects_sV.h"

// for editing optical flow
#include "flowEdit/flowEditWindow.h"

#include "logbrowserdialog.h"


extern QPointer<LogBrowserDialog> logBrowser;

MainWindow::MainWindow(const QString& projectPath, QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow),
    m_previewProgress(nullptr),
    m_renderProgressDialog(nullptr),
    m_flowExaminer(nullptr),
    m_cs(this)
{
    ui->setupUi(this);
    
    m_project = new Project_sV();
    
    m_wCanvas = new Canvas(m_project, this);
    setCentralWidget(m_wCanvas);
    
    createActions();
    createRecentMenu();
    createDockWindows();
    createPreviewLoader();
    createPlayback();
    updateMonitorHints();

    m_previewProgress = new QProgressBar(this);
    m_previewProgress->setMaximumWidth(200);
    m_previewProgress->setFormat(tr("Preview %p %"));
    m_previewProgress->setToolTip(tr("The preview video for the monitors is being prepared. "
                                     "The project can be used meanwhile."));
    m_previewProgress->hide();
    statusBar()->addPermanentWidget(m_previewProgress);

    // The title marker (*) follows the undo history: undoing back to the saved state clears it.
    connect(&m_undoGroup, &QUndoGroup::cleanChanged, this, [this](bool clean) {
        setWindowModified(!clean);
    });
    m_undoGroup.addStack(m_project->undoStack());
    m_undoGroup.setActiveStack(m_project->undoStack());
    
    updateWindowTitle();
    setWindowIcon(QIcon(":/icons/slowmoIcon.png"));
    
    QSettings settings;
    bool show = settings.value("ui/displayHelp", true).toBool();
    m_wCanvas->showHelp(show);
    settings.sync();
    
    restoreGeometry(settings.value("mainwindow/geometry").toByteArray());
    restoreState(settings.value("mainwindow/windowState").toByteArray());
    
    if (!projectPath.isEmpty()) {
        loadProject(projectPath);
    }

    if (qEnvironmentVariableIntValue("SV_PREVIEW_TIMING") != 0) {
        // Measures UI-thread stalls (spec 007, H2): a 10 ms timer, the largest gap per second
        auto *tick = new QTimer(this);
        auto *clock = new QElapsedTimer();
        clock->start();
        auto last = std::make_shared<qint64>(0);
        auto largest = std::make_shared<qint64>(0);
        auto reported = std::make_shared<qint64>(0);
        connect(tick, &QTimer::timeout, this, [=]() {
            const qint64 now = clock->nsecsElapsed();
            *largest = qMax(*largest, now - *last);
            *last = now;
            if (now - *reported >= 1000000000) {
                if (*largest > 20000000) {
                    qInfo().noquote() << QString("UI stall: largest gap between 10 ms ticks %1 ms")
                                         .arg(*largest / 1e6, 0, 'f', 1);
                }
                *largest = 0;
                *reported = now;
            }
        });
        connect(this, &QObject::destroyed, [clock]() { delete clock; });
        tick->setTimerType(Qt::PreciseTimer);
        tick->start(10);
    }
}

MainWindow::~MainWindow()
{
    m_playback->stop();
    delete m_previewLoader; // uses the frame source of the project
    m_previewLoader = nullptr;
    delete ui;
    delete m_wInputMonitor;
    delete m_wCurveMonitor;
    delete m_wInputMonitorDock;
    delete m_wCurveMonitorDock;
    delete m_wRenderPreview;
    delete m_wRenderPreviewDock;
    delete m_wNodeDock;
    delete m_wNodeDockDock;

    delete m_project;

    // shoudl check task ?
    m_rendererThread.quit();
    m_rendererThread.wait();

    delete m_renderProgressDialog;
    delete m_flowExaminer;


}

void MainWindow::createActions()
{
    ui->actionNew->setShortcut(QKeySequence(QKeySequence::New));
    ui->actionOpen->setShortcut(QKeySequence(QKeySequence::Open));
    ui->actionSave->setShortcut(QKeySequence(QKeySequence::Save));
    ui->actionSave_as->setShortcut(QKeySequence("Shift+Ctrl+S"));
    ui->actionShortcuts->setShortcut(QKeySequence("Ctrl+H"));
    ui->actionRender->setShortcut(QKeySequence("Ctrl+R"));
    ui->actionRenderPreview->setShortcut(QKeySequence("Shift+Ctrl+R"));
    ui->actionExamineFlow->setShortcut(QKeySequence("Shift+Ctrl+X"));
    ui->actionPreferences->setShortcut(QKeySequence("Ctrl+,"));
    ui->actionAbout->setShortcut(QKeySequence("F1"));
    ui->actionQuit->setShortcut(QKeySequence(QKeySequence::Quit));
    ui->actionZoomIn->setShortcut(QKeySequence(QKeySequence::ZoomIn));
    ui->actionZoomOut->setShortcut(QKeySequence(QKeySequence::ZoomOut));
    
    m_cs.addShortcut("h", Help, tr("Show help overlay"));
    m_cs.addShortcut("q-q", Quit, tr("Quit"));
    m_cs.addShortcut("n", New, tr("New project"));
    m_cs.addShortcut("o", Open, tr("Open project"));
    m_cs.addShortcut("s-s", Save_Same, tr("Save"));
    m_cs.addShortcut("s-a", Save_As, tr("Save as ..."));
    m_cs.addShortcut("a", Abort, tr("Abort move"));
    m_cs.addShortcut("a-s", Abort_Selection, tr("Unselect all"));
    m_cs.addShortcut("d-n", Delete_Node, tr("Delete selected nodes"));
    m_cs.addShortcut("t-s", Tool_Select, tr("Selecting tool"));
    m_cs.addShortcut("t-m", Tool_Move, tr("Move tool"));
    m_cs.addShortcut("t-t", Tag, tr("Insert label (tag)"));
    
    connect(&m_cs, SIGNAL(signalShortcutUsed(int)), this, SLOT(slotShortcutUsed(int)));

    createEditMenu();
    
    connect(this, SIGNAL(deleteNodes()), m_wCanvas, SLOT(slotDeleteNodes()));
    connect(this, SIGNAL(setMode(Canvas::ToolMode)), m_wCanvas, SLOT(slotSetToolMode(Canvas::ToolMode)));
    connect(this, SIGNAL(abort(Canvas::Abort)), m_wCanvas, SLOT(slotAbort(Canvas::Abort)));
    connect(this, SIGNAL(addTag()), m_wCanvas, SLOT(slotAddTag()));
    
    connect(ui->actionZoomIn, SIGNAL(triggered()), m_wCanvas, SLOT(slotZoomIn()));
    connect(ui->actionZoomOut, SIGNAL(triggered()), m_wCanvas, SLOT(slotZoomOut()));
    
    connect(m_wCanvas, SIGNAL(signalMouseInputTimeChanged(qreal)),
            this, SLOT(slotForwardInputPosition(qreal)));
    connect(m_wCanvas, SIGNAL(signalMouseCurveSrcTimeChanged(qreal)),
            this, SLOT(slotForwardCurveSrcPosition(qreal)));
    connect(m_wCanvas, &Canvas::signalEditFlow, this, &MainWindow::slotEditFlow);
    
    
    connect(ui->actionNew, SIGNAL(triggered()), this, SLOT(slotNewProject()));
    connect(ui->actionOpen, SIGNAL(triggered()), this, SLOT(slotLoadProjectDialog()));
    connect(ui->actionSave, SIGNAL(triggered()), this, SLOT(slotSaveProject()));
    connect(ui->actionSave_as, SIGNAL(triggered()), this, SLOT(slotSaveProjectDialog()));
    connect(ui->actionRender, SIGNAL(triggered()), this, SLOT(slotShowRenderDialog()));
    connect(ui->actionRenderPreview, SIGNAL(triggered()), this, SLOT(slotUpdateRenderPreview()));
    connect(ui->actionExamineFlow, SIGNAL(triggered()), this, SLOT(slotShowFlowExaminerDialog()));
    connect(ui->actionPreferences, SIGNAL(triggered()), this, SLOT(slotShowPreferencesDialog()));
    connect(ui->actionShortcuts, SIGNAL(triggered()), this, SLOT(slotToggleHelp()));
    connect(ui->actionAbout, SIGNAL(triggered()), this, SLOT(slotShowAboutDialog()));
    connect(ui->actionQuit, SIGNAL(triggered()), this, SLOT(close()));
    connect(ui->actionProjectPreferences, SIGNAL(triggered()), this, SLOT(slotShowProjectPreferencesDialog()));
    connect(ui->actionCache, &QAction::triggered, this, [this]() {
        if (m_project != nullptr) {
            CacheDialog dialog(m_project, this);
            dialog.exec();
        }
    });
    connect(ui->actionEdit_Flow, SIGNAL(triggered()), this, SLOT(slotShowFlowEditWindow()));
    connect(ui->actionDebug_Window, SIGNAL(toggled(bool)), this, SLOT(slotShowDebugWindow(bool)));
}

void MainWindow::createDockWindows()
{
    m_wInputMonitor = new FrameMonitor(this);
    m_wInputMonitorDock = new QDockWidget(tr("Input monitor"), this);
    m_wInputMonitorDock->setWidget(m_wInputMonitor);
    m_wInputMonitorDock->setObjectName("inputMonitor");
    addDockWidget(Qt::TopDockWidgetArea, m_wInputMonitorDock);
    
    m_wCurveMonitor = new FrameMonitor(this);
    m_wCurveMonitorDock = new QDockWidget(tr("Curve monitor"), this);
    m_wCurveMonitorDock->setWidget(m_wCurveMonitor);
    m_wCurveMonitorDock->setObjectName("curveMonitor");
    addDockWidget(Qt::TopDockWidgetArea, m_wCurveMonitorDock);
    
    m_wRenderPreview = new RenderPreview(m_project, this);
    m_wRenderPreviewDock = new QDockWidget(tr("Render preview"), this);
    m_wRenderPreviewDock->setWidget(m_wRenderPreview);
    m_wRenderPreviewDock->setObjectName("renderPreview");
    addDockWidget(Qt::TopDockWidgetArea, m_wRenderPreviewDock);
    m_wNodeDock = new NodeDock(m_project, this);
    m_wNodeDockDock = new QDockWidget(tr("Node"), this);
    m_wNodeDockDock->setWidget(m_wNodeDock);
    m_wNodeDockDock->setObjectName("nodeDock");
    addDockWidget(Qt::RightDockWidgetArea, m_wNodeDockDock);
    connect(m_wCanvas, &Canvas::curveViewChanged, m_wNodeDock, &NodeDock::slotRefresh);

    // View menu: snapping, then the docks (by their title), then the other windows
    m_aSnapToFrames = new QAction(tr("&Snap to frames"), this);
    m_aSnapToFrames->setCheckable(true);
    m_aSnapToFrames->setChecked(m_project->preferences()->snapToFrames());
    m_aSnapToFrames->setToolTip(tr("Snap nodes and tags to output and source frames. "
                                   "Hold Shift while dragging to place a node freely."));
    connect(m_aSnapToFrames, &QAction::toggled, this, [this](bool on) {
        m_project->preferences()->snapToFrames() = on;
    });
    QAction *beforeDebug = ui->actionDebug_Window;
    ui->menuView->insertAction(beforeDebug, m_aSnapToFrames);
    ui->menuView->insertSeparator(beforeDebug);
    for (QDockWidget *dock : { m_wInputMonitorDock, m_wCurveMonitorDock, m_wRenderPreviewDock, m_wNodeDockDock }) {
        ui->menuView->insertAction(beforeDebug, dock->toggleViewAction());
    }
    ui->menuView->insertSeparator(beforeDebug);
}

void MainWindow::createPreviewLoader()
{
    delete m_previewLoader;
    m_previewLoader = new PreviewLoader_sV(m_project->frameSource(), this);
    connect(m_previewLoader, &PreviewLoader_sV::frameReady, this, [this](int channel, int, const QImage &image) {
        FrameMonitor *monitor = channel == PreviewLoader_sV::InputMonitor ? m_wInputMonitor : m_wCurveMonitor;
        monitor->slotLoadImage(image);
    });
    connect(m_previewLoader, &PreviewLoader_sV::frameNotReady, this, [this](int channel, int) {
        (channel == PreviewLoader_sV::InputMonitor ? m_wInputMonitor : m_wCurveMonitor)->slotShowNotReady();
    });
    // Frames that were not ready are loaded when their segment is (spec 007, H3)
    connect(m_project->frameSource(), &AbstractFrameSource_sV::signalPreviewSegmentsReady,
            m_previewLoader, &PreviewLoader_sV::retryNotReady);
    for (FrameMonitor *monitor : {m_wInputMonitor, m_wCurveMonitor}) {
        connect(m_project->frameSource(), &AbstractFrameSource_sV::signalPreviewProgress,
                monitor, &FrameMonitor::slotSetPreviewProgress);
    }
}

void MainWindow::updateMonitorHints()
{
    const bool noVideo = m_project->frameSource()->frameSize().isEmpty();
    const QString hint = noVideo ? tr("No video loaded.\nCreate a new project to get started.") : QString();
    m_wInputMonitor->slotSetHint(hint);
    m_wCurveMonitor->slotSetHint(hint);
}

void MainWindow::createPlayback()
{
    m_playback = new Playback(this);
    m_playback->setProject(m_project, m_previewLoader);

    m_aPlay = new QAction(this);
    m_aPlay->setShortcut(QKeySequence(Qt::Key_Space));
    m_aPlay->setShortcutContext(Qt::WindowShortcut);
    updatePlayAction(false);
    connect(m_aPlay, &QAction::triggered, this, [this]() {
        if (m_playback->isPlaying()) {
            m_playback->stop();
        } else {
            m_playback->play(m_wCanvas->playhead());
        }
    });

    // Replays from the start of the curve, also while playing (spec 007, H4)
    m_aPlayFromStart = new QAction(tr("Play from &start"), this);
    m_aPlayFromStart->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_Space));
    m_aPlayFromStart->setShortcutContext(Qt::WindowShortcut);
    m_aPlayFromStart->setIcon(style()->standardIcon(QStyle::SP_MediaSkipBackward));
    m_aPlayFromStart->setToolTip(tr("Play the curve from its first node (Shift+Space); "
                                    "during playback, start again from there."));
    m_aPlayFromStart->setStatusTip(m_aPlayFromStart->toolTip());
    connect(m_aPlayFromStart, &QAction::triggered, this, [this]() {
        if (m_project->nodes()->size() >= 2) {
            m_wCanvas->slotSetPlayhead(m_project->nodes()->startTime());
        }
        m_playback->play(m_project->nodes()->size() >= 2 ? m_project->nodes()->startTime() : 0);
    });

    m_aSmoothPreview = new QAction(tr("Smooth p&review"), this);
    m_aSmoothPreview->setCheckable(true);
    m_aSmoothPreview->setChecked(m_settings.value("ui/smoothPreview", false).toBool());
    m_aSmoothPreview->setToolTip(tr("Play with interpolated frames (Fast interpolation on the preview "
                                    "frames) instead of the nearest source frame. Smoother, but needs "
                                    "more processor time; frames that are not ready in time are shown "
                                    "without interpolation. Off by default."));
    m_playback->setSmooth(m_aSmoothPreview->isChecked());
    connect(m_aSmoothPreview, &QAction::toggled, this, [this](bool on) {
        m_settings.setValue("ui/smoothPreview", on);
        m_playback->setSmooth(on);
    });

    QAction *beforeSnap = m_aSnapToFrames;
    ui->menuView->insertAction(beforeSnap, m_aPlay);
    ui->menuView->insertAction(beforeSnap, m_aPlayFromStart);
    ui->menuView->insertAction(beforeSnap, m_aSmoothPreview);
    ui->menuView->insertSeparator(beforeSnap);
    ui->mainToolBar->addAction(m_aPlayFromStart);
    ui->mainToolBar->addAction(m_aPlay);
    ui->mainToolBar->addAction(m_aSmoothPreview);
    ui->mainToolBar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    connect(m_wCanvas, &Canvas::playheadRequested, m_playback, &Playback::seek);
    connect(m_playback, &Playback::positionChanged, m_wCanvas, &Canvas::slotSetPlayhead);
    connect(m_playback, &Playback::frameReady, m_wCurveMonitor, &FrameMonitor::slotLoadImage);
    connect(m_playback, &Playback::playingChanged, this, &MainWindow::updatePlayAction);
    connect(m_playback, &Playback::statusMessage, statusBar(), &QStatusBar::showMessage);
}

void MainWindow::updatePlayAction(bool playing)
{
    m_aPlay->setIcon(style()->standardIcon(playing ? QStyle::SP_MediaPause : QStyle::SP_MediaPlay));
    m_aPlay->setText(playing ? tr("&Pause") : tr("&Play"));
    m_aPlay->setToolTip(tr("Play the curve from the playhead in real time at the render frame rate "
                           "(Space; Shift+Space plays from the start). Click below the curve, on the "
                           "time axis, to move the playhead."));
    m_aPlay->setStatusTip(m_aPlay->toolTip());
}

void MainWindow::createEditMenu()
{
    QMenu *edit = new QMenu(tr("&Edit"), this);
    menuBar()->insertMenu(ui->menuProject->menuAction(), edit);

    QAction *undo = m_undoGroup.createUndoAction(this, tr("&Undo"));
    undo->setShortcut(QKeySequence::Undo);
    QAction *redo = m_undoGroup.createRedoAction(this, tr("&Redo"));
    redo->setShortcuts({ QKeySequence("Ctrl+Shift+Z"), QKeySequence("Ctrl+Y") });
    edit->addAction(undo);
    edit->addAction(redo);
    edit->addSeparator();

    // The two-key shortcuts (e.g. "d n") are handled by CombinedShortcuts; they are shown
    // after a tab so that the menu lists them.
    edit->addAction(tr("&Delete selected nodes") + "\tD, N", this, [this]() { emit deleteNodes(); });
    edit->addAction(tr("U&nselect all") + "\tA, S", this, [this]() { emit abort(Canvas::Abort_Selection); });
    edit->addAction(tr("Insert &tag …") + "\tT, T", this, [this]() { emit addTag(); });
    edit->addSeparator();

    m_toolGroup = new QActionGroup(this);
    m_aToolSelect = edit->addAction(tr("&Select tool (add, select and move nodes)") + "\tT, S",
                                    this, [this]() { emit setMode(Canvas::ToolMode_Select); });
    m_aToolMove = edit->addAction(tr("&Move tool (shift all nodes right of the mouse)") + "\tT, M",
                                  this, [this]() { emit setMode(Canvas::ToolMode_Move); });
    for (QAction *a : { m_aToolSelect, m_aToolMove }) {
        a->setCheckable(true);
        m_toolGroup->addAction(a);
    }
    m_aToolSelect->setChecked(true);
}

bool MainWindow::okToContinue()
{
    if (isWindowModified()) {
        int r = QMessageBox::warning(this, tr("slowmoUI"),
                        tr("The document has been modified.\n"
                           "Do you want to save your changes?"),
                        QMessageBox::Yes | QMessageBox::No
                        | QMessageBox::Cancel);
        if (r == QMessageBox::Yes) {
            if (m_project->projectFilename().isEmpty()) {
                slotSaveProjectDialog();
            } else {
                slotSaveProject();
            }
            // Continue only if the project was saved
            return !isWindowModified();
        } else if (r == QMessageBox::Cancel) {
            return false;
        }
    }
    return true;
}

void MainWindow::closeEvent(QCloseEvent *e)
{
	if (okToContinue()) {
        qDebug() << "closing";
        m_settings.setValue("mainwindow/geometry", saveGeometry());
        m_settings.setValue("mainwindow/windowState", saveState());
        logBrowser->close();
	    QMainWindow::closeEvent(e);
	}
}





////////// Shortcuts

void MainWindow::slotShortcutUsed(int id)
{
    if (id == Quit) {
        qApp->quit();
    } else if (id == Abort_Selection) {
        emit abort(Canvas::Abort_Selection);
    } else if (id == Delete_Node) {
        emit deleteNodes();
    } else if (id == Tool_Select) {
        m_aToolSelect->setChecked(true);
        emit setMode(Canvas::ToolMode_Select);
    } else if (id == Tool_Move) {
        m_aToolMove->setChecked(true);
        emit setMode(Canvas::ToolMode_Move);
    } else if (id == Tag) {
        emit addTag();
    } else if (id == Save_Same) {
        slotSaveProject();
    } else if (id == Save_As) {
        slotSaveProjectDialog();
    } else if (id == Abort) {
        emit abort(Canvas::Abort_General);
    } else if (id == Help) {
        slotToggleHelp();
    } else if (id == New) {
        slotNewProject();
    } else if (id == Open) {
        slotLoadProjectDialog();
    }
}


////////// Project R/W

void MainWindow::slotNewProject()
{
    NewProjectDialog npd(this);
    if (npd.exec() == QDialog::Accepted) {
        try {
            Project_sV *project = npd.buildProject();

            project->preferences()->viewport_secRes() = QPointF(400, 400)/project->frameSource()->framesCount()*project->frameSource()->fps()->fps();

            /* add a first (default) node */
            Node_sV snode;
            snode.setX(0.0);
            snode.setY(0.0);
            project->nodes()->add(snode);

            // Save project
            XmlProjectRW_sV writer;
            
            //qDebug() << "Saving project as " << npd.filename;
            // check if directory exist ...
            QFileInfo projfile(npd.projectFilename());
            QDir dir(projfile.absoluteDir());
            if (!dir.exists()) {
                dir.mkpath(".");
            }
            
            try {
                writer.saveProject(project, npd.projectFilename());
                statusBar()->showMessage(QString(tr("Saved project as: %1")).arg(npd.projectFilename()));
                setWindowModified(false);
                addRecentProject(npd.projectFilename());
            } catch (Error_sV &err) {
                QMessageBox(QMessageBox::Warning, tr("Error writing project file"), err.message()).exec();
            }
            
            m_projectPath = npd.projectFilename();

            loadProject(project);
            QTimer::singleShot(0, this, &MainWindow::notifyVariableFrameRate);

            m_wCanvas->showHelp(true);

        } catch (FrameSourceError &err) {
            QMessageBox(QMessageBox::Warning, "Frame source error", err.message()).exec();
        }
    }
}

void MainWindow::loadProject(Project_sV *project)
{
    Q_ASSERT(project != nullptr);
    resetDialogs();

    Project_sV *projTemp = nullptr;
    if (m_project != nullptr) {
        projTemp = m_project;
    }
    m_playback->setProject(nullptr, nullptr);
    m_project = project;
    // The loader of the old project stops before that project is deleted
    createPreviewLoader();
    m_playback->setProject(m_project, m_previewLoader);
    m_wCanvas->load(m_project);
    m_wCanvas->slotSetPlayhead(-1);
    // No frame of the previous project stays visible (F19)
    m_wInputMonitor->slotClear();
    m_wCurveMonitor->slotClear();
    updateMonitorHints();
    m_wRenderPreview->load(m_project);
    m_wNodeDock->load(m_project);
    m_aSnapToFrames->setChecked(m_project->preferences()->snapToFrames());

    // A new project starts with an empty history and is unmodified.
    // The old stack is removed from the group when the old project is deleted.
    m_undoGroup.addStack(m_project->undoStack());
    m_undoGroup.setActiveStack(m_project->undoStack());
    setWindowModified(false);
    updateWindowTitle();

    // Do not delete the old project object earlier to avoid segfaults
    // (may still be used in the ShutterFunction dialog e.g.)
    delete projTemp;

    connect(m_project->frameSource(), SIGNAL(signalNextTask(QString,int)), this, SLOT(slotNewFrameSourceTask(QString,int)));
    connect(m_project->frameSource(), SIGNAL(signalAllTasksFinished()), this, SLOT(slotFrameSourceTasksFinished()));
    connect(m_project->frameSource(), SIGNAL(signalTaskProgress(int)), this, SLOT(slotFrameSourceProgress(int)));

    connect(m_project, &Project_sV::signalWarning, this, &MainWindow::slotProjectWarning);
    m_project->maintainCache();
    m_project->frameSource()->initialize();
}

void MainWindow::slotProjectWarning(const QString &message)
{
    QMessageBox::warning(this, tr("slowmoVideo"), message);
}

void MainWindow::slotEditFlow(int frame)
{
    if (m_project == nullptr) {
        return;
    }
    const FrameSize size = m_project->preferences()->renderFrameSize();
    QString file;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    try {
        file = m_project->flowSource()->exportForEditing(frame, size);
    } catch (Error_sV &err) {
        QApplication::restoreOverrideCursor();
        QMessageBox::warning(this, tr("Edit optical flow"), err.message());
        return;
    }
    QApplication::restoreOverrideCursor();
    FlowEditWindow *window = new FlowEditWindow();
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->setOpenDirectory(QFileInfo(file).absolutePath());
    window->loadFlow(file);
    window->show();
}
void MainWindow::createRecentMenu()
{
    m_recentMenu = new QMenu(tr("Open &Recent"), this);
    m_recentMenu->setToolTipsVisible(true);
    ui->menuSlowmoVideo_UI->insertMenu(ui->actionSave, m_recentMenu);
    // Missing files are marked when the menu opens
    connect(m_recentMenu, &QMenu::aboutToShow, this, &MainWindow::updateRecentMenu);
    updateRecentMenu();
}

void MainWindow::updateRecentMenu()
{
    m_recentMenu->clear();
    const QStringList paths = RecentProjects_sV(m_settings).list();
    QStringList names;
    for (const QString &path : paths) {
        names << QFileInfo(path).fileName();
    }
    for (int i = 0; i < paths.size(); i++) {
        const QString &path = paths.at(i);
        const QFileInfo info(path);
        QString text = names.at(i);
        if (names.count(text) > 1) {
            text += QString(" — %1").arg(QDir::toNativeSeparators(info.absolutePath()));
        }
        const bool exists = info.isFile();
        if (!exists) {
            text = tr("%1 (not found)").arg(text);
        }
        text.replace("&", "&&");
        // &1 … &9, &0 for the tenth
        QAction *action = m_recentMenu->addAction(QString("&%1 %2").arg((i + 1) % 10).arg(text));
        action->setToolTip(QDir::toNativeSeparators(path));
        if (!exists) {
            // Greyed out, but it can still be chosen to remove it
            QFont font = action->font();
            font.setItalic(true);
            action->setFont(font);
            action->setIcon(style()->standardIcon(QStyle::SP_MessageBoxWarning));
        }
        connect(action, &QAction::triggered, this, [this, path]() { openRecentProject(path); });
    }
    m_recentMenu->addSeparator();
    QAction *clear = m_recentMenu->addAction(tr("&Clear Recent Projects"));
    connect(clear, &QAction::triggered, this, [this]() {
        RecentProjects_sV(m_settings).clear();
        updateRecentMenu();
    });
    m_recentMenu->setEnabled(!paths.isEmpty());
}

void MainWindow::addRecentProject(const QString &path)
{
    RecentProjects_sV(m_settings).add(path);
    updateRecentMenu();
}

void MainWindow::openRecentProject(const QString &path)
{
    if (!QFileInfo(path).isFile()) {
        QMessageBox::information(this, tr("Open Recent"),
                                 tr("The project %1 does not exist any more. It is removed from the list.")
                                 .arg(QDir::toNativeSeparators(path)));
        RecentProjects_sV(m_settings).remove(path);
        updateRecentMenu();
        return;
    }
    if (okToContinue()) {
        loadProject(path);
    }
}

void MainWindow::slotLoadProjectDialog()
{
	if (okToContinue()) {
	    QString dir = m_settings.value("directories/lastOpenedProject", QDir::current().absolutePath()).toString();
    	QString file = QFileDialog::getOpenFileName(this, tr("Load Project"), dir, tr("slowmoVideo projects (*.sVproj)"));

	    if (!file.isEmpty()) {
    	    qDebug() << file;
        	loadProject(QFileInfo(file).absoluteFilePath());
	    }
	}
}

void MainWindow::loadProject(QString path)
{
    m_settings.setValue("directories/lastOpenedProject", path);
    XmlProjectRW_sV reader;
    try {
        QString warning;
        Project_sV *project = reader.loadProject(path, &warning);
        if (warning.length() > 0) {
            QMessageBox(QMessageBox::Warning, tr("Warning"), warning).exec();
        }
        m_projectPath = path;
        loadProject(project);
        addRecentProject(path);
        // After the main window is shown (a project given on the command line is loaded before)
        QTimer::singleShot(0, this, [this]() {
            askAboutOldCache();
            notifyVariableFrameRate();
        });
    } catch (FrameSourceError &err) {
        QMessageBox(QMessageBox::Warning, tr("Frame source error"), err.message()).exec();
    } catch (Error_sV &err) {
        QMessageBox(QMessageBox::Warning, tr("Error"), err.message()).exec();
    }
}


void MainWindow::askAboutOldCache()
{
    if (m_project == nullptr || m_project->oldCacheHandled()) {
        return;
    }
    const QStringList folders = m_project->oldCacheFolders();
    if (folders.isEmpty()) {
        return;
    }
    qint64 bytes = 0;
    QStringList names;
    for (const QString &folder : folders) {
        bytes += CacheLocation_sV::diskUsage(folder);
        names << QDir::toNativeSeparators(folder);
    }
    QMessageBox box(QMessageBox::Question, tr("Old cache folders"),
                    tr("The project folder contains folders from an older version of slowmoVideo. "
                       "They are no longer used; frames and flow are now kept in %1.\n\n%2\n\n"
                       "They use %3. Delete them?")
                    .arg(QDir::toNativeSeparators(CacheLocation_sV::root()), names.join("\n"),
                         QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeIecFormat)),
                    QMessageBox::NoButton, this);
    QPushButton *deleteButton = box.addButton(tr("Delete"), QMessageBox::DestructiveRole);
    QPushButton *keepButton = box.addButton(tr("Keep"), QMessageBox::RejectRole);
    box.setDefaultButton(keepButton);
    box.setEscapeButton(keepButton);
    box.exec();
    if (box.clickedButton() == deleteButton && !m_project->deleteOldCacheFolders()) {
        QMessageBox(QMessageBox::Warning, tr("Old cache folders"),
                    tr("Some of the old cache folders could not be deleted.")).exec();
    }
    m_project->setOldCacheHandled(true);
    // The answer is stored in the project file. The project has just been opened and has
    // no other changes, so it is saved right away.
    if (!isWindowModified()) {
        slotSaveProject();
    }
}

void MainWindow::notifyVariableFrameRate()
{
    const VideoFrameSource_sV *video = dynamic_cast<const VideoFrameSource_sV *>(m_project->frameSource());
    if (video == nullptr || !video->mediaInfo().vfr || m_project->preferences()->vfrNoticeShown()) {
        return;
    }
    const MediaInfo_sV &info = video->mediaInfo();
    QMessageBox::information(this, tr("Variable frame rate"),
                             tr("%1 has a variable frame rate. slowmoVideo uses its %2 frames one after "
                                "the other at %3 fps, so times in the project can differ slightly from "
                                "the times in the video.")
                             .arg(QFileInfo(info.filename).fileName()).arg(info.frameCount)
                             .arg(info.fps(), 0, 'f', 3));
    m_project->preferences()->vfrNoticeShown() = true;
    if (!isWindowModified() && !m_project->projectFilename().isEmpty()) {
        slotSaveProject();
    }
}

void MainWindow::slotSaveProject(QString filename)
{
    if (filename.length() == 0) {
        filename = m_project->projectFilename();
    }	
    if (filename.length() == 0) {
        qDebug() << "No filename given, won't save. (Perhaps an empty project?)";
        statusBar()->showMessage(tr("No filename given, won't save. (Perhaps an empty project?)"), 5000);
    } else {
        qDebug() << "Saving project as " << filename;
        try {
            // Save As: the copy gets a new ID and a copy of the project cache, so that
            // editing flow in one of them does not change the other (spec 005).
            const bool saveAs = !m_project->projectFilename().isEmpty()
                    && QFileInfo(filename).absoluteFilePath() != QFileInfo(m_project->projectFilename()).absoluteFilePath();
            if (saveAs && !m_project->becomeCopy(filename)) {
                QMessageBox(QMessageBox::Warning, tr("Save As"),
                            tr("The cache of the project could not be copied completely to %1. "
                               "Missing frames and flow will be computed again.")
                            .arg(m_project->projectCacheDir().absolutePath())).exec();
            }
            XmlProjectRW_sV writer;
            writer.saveProject(m_project, filename);
            statusBar()->showMessage(QString(tr("Saved project as: %1")).arg(filename));
            // Save As: the open project is now the new file (#135); later saves go there.
            if (QFileInfo(filename).absoluteFilePath() != QFileInfo(m_projectPath).absoluteFilePath()) {
                m_projectPath = QFileInfo(filename).absoluteFilePath();
                m_settings.setValue("directories/lastOpenedProject", m_projectPath);
                updateWindowTitle();
            }
            m_project->undoStack()->setClean();
            setWindowModified(false);
            addRecentProject(filename);
        } catch (Error_sV &err) {
            QMessageBox(QMessageBox::Warning, tr("Error writing project file"), err.message()).exec();
        }
    }
}
void MainWindow::slotSaveProjectDialog()
{
    QFileDialog dialog(this, tr("Save project"));
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setDefaultSuffix("sVproj");
    dialog.setNameFilter(tr("slowmoVideo projects (*.sVproj)"));
    dialog.setFileMode(QFileDialog::AnyFile);
    dialog.setDirectory(QFileInfo(m_project->projectFilename()).absolutePath());
    if (dialog.exec() == QDialog::Accepted) {
        slotSaveProject(dialog.selectedFiles().at(0));
    }
}



////////// UI interaction

void MainWindow::slotToggleHelp()
{
    m_wCanvas->toggleHelp();
}
void MainWindow::displayHelp(QPainter &davinci) const
{
    QString helpText = m_cs.shortcutList()
            + tr("\nNavigation: [Shift] Scroll, Drag, [Ctrl] Scroll to zoom")
            + tr("\nAdd node: Click   Move nodes: Drag")
            + tr("\n  [Ctrl] Drag: one axis only   [Shift] Drag: no snapping to frames")
            + tr("\nUndo: Ctrl+Z   Redo: Ctrl+Shift+Z")
            + tr("\nPlay/pause: Space   Play from the start: Shift+Space\n"
                 "Move the playhead: click below the curve");

    // Own pen: the canvas may have left any colour set, e.g. the playhead's
    davinci.save();
    davinci.setPen(Qt::white);

    QRect content;
    const QPoint topLeft(10, 10);
    const QPoint padding(10, 10);

    // Check how big the text's bounding box will be
    davinci.drawText(QRect(0,0,0,0), Qt::AlignLeft | Qt::TextExpandTabs, helpText, &content);

    // Draw the background
    content.adjust(topLeft.x(), topLeft.y(), topLeft.x()+2*padding.x(), topLeft.y()+2*padding.y());
    davinci.fillRect(content, QColor(0,0,40, 200));

    // Really draw the text now
    content.translate(padding);
    davinci.drawText(content, Qt::AlignLeft, helpText, &content);
    davinci.restore();
}
void MainWindow::slotForwardInputPosition(qreal frame)
{
    if (m_project->frameSource()->frameSize().isEmpty()) {
        return; // no video: the monitors show a hint
    }
    if (0 <= frame && frame < m_project->frameSource()->framesCount()) {
        m_previewLoader->request(PreviewLoader_sV::InputMonitor, qFloor(frame));
    }
}
void MainWindow::slotForwardCurveSrcPosition(qreal frame)
{
    if (m_playback->isPlaying()) {
        return; // the curve monitor shows the playback
    }
    if (m_project->frameSource()->frameSize().isEmpty()) {
        return; // no video: the monitors show a hint
    }
    if (0 <= frame && frame < m_project->frameSource()->framesCount()) {
        m_previewLoader->request(PreviewLoader_sV::CurveMonitor, qFloor(frame));
    }
}
void MainWindow::slotUpdateRenderPreview()
{
    m_wRenderPreview->slotRenderAt(m_project->snapToOutFrame(
                                       m_wCanvas->prevMouseTime().x(), false,
                                       m_project->preferences()->renderFPS(), nullptr)
                                   );
}


void MainWindow::updateWindowTitle()
{
    QString project(tr("empty project"));
    if (m_projectPath.length() > 0) {
        project = m_projectPath;        
    }
    // The application display name ("slowmoVideo") is appended by Qt
    setWindowTitle(QString("%1[*]").arg(project));
}



////////// Dialogues

void MainWindow::resetDialogs()
{
    m_previewProgress->hide();
    if (m_renderProgressDialog != nullptr) {
        m_renderProgressDialog->close();
        delete m_renderProgressDialog;
        m_renderProgressDialog = nullptr;
    }
    if (m_flowExaminer != nullptr) {
        m_flowExaminer->close();
        delete m_flowExaminer;
        m_flowExaminer = nullptr;
    }
}

void MainWindow::slotShowAboutDialog()
{
    AboutDialog dialog(this);
    dialog.exec();
}

void MainWindow::slotShowPreferencesDialog()
{
    PreferencesDialog dialog;
    dialog.exec();
    // Use the new flow method (if it has changed)
    m_project->reloadFlowSource();
}

void MainWindow::slotShowProjectPreferencesDialog()
{
    ProjectPreferencesDialog ppd(m_project, this);
    if (ppd.exec() == QDialog::Accepted && ppd.cacheLocationChanged()) {
        // The cache has moved; the project file must say where it is now.
        setWindowModified(true);
    }
}

void MainWindow::slotShowFlowExaminerDialog()
{
    if (m_flowExaminer == nullptr) {
        m_flowExaminer = new FlowExaminer(m_project, this);
    }

    int frame = floor(m_wCanvas->prevMouseInFrame());
    if (frame+1 >= m_project->frameSource()->framesCount()) {
        frame = m_project->frameSource()->framesCount()-2;
    }
    if (frame < 0) { frame = 0; }

    m_flowExaminer->show();
    m_flowExaminer->examine(frame);
}

void MainWindow::slotShowRenderDialog()
{
    if (m_project->renderTask() != nullptr) {
        disconnect(SIGNAL(signalRendererContinue()), m_project->renderTask());
    }
    
    RenderingDialog renderingDialog(m_project, this);
    if (renderingDialog.exec() == QDialog::Accepted) {
        
        RenderTask_sV *task = renderingDialog.buildTask();
        if (task != nullptr) {
            task->moveToThread(&m_rendererThread);
            
            if (m_project->renderTask() != nullptr) {
                disconnect(SIGNAL(signalRendererContinue()), m_project->renderTask());
            }
            //m_project->replaceRenderTask(task);
            
            if (m_renderProgressDialog == nullptr) {
                m_renderProgressDialog = new ProgressDialog(this);
                m_renderProgressDialog->setWindowTitle(tr("Rendering progress"));
            } else {
                m_renderProgressDialog->disconnect();
            }
            
            connect(task, SIGNAL(signalNewTask(QString,int)), m_renderProgressDialog, SLOT(slotNextTask(QString,int)));
            connect(task, SIGNAL(signalItemDesc(QString)), m_renderProgressDialog, SLOT(slotTaskItemDescription(QString)));
            connect(task, SIGNAL(signalTaskProgress(int)), m_renderProgressDialog, SLOT(slotTaskProgress(int)));
            connect(task, SIGNAL(signalRenderingFinished(QString)), m_renderProgressDialog, SLOT(slotAllTasksFinished(QString)));
            // Say where the result is (003 B11)
            const QString output = m_project->preferences()->renderTarget() == "images"
                    ? m_project->preferences()->imagesOutputDir() : m_project->preferences()->videoFilename();
            connect(task, &RenderTask_sV::signalRenderingFinished, m_renderProgressDialog, [this, output](const QString &time) {
                m_renderProgressDialog->slotTaskItemDescription(tr("Finished in %1. Written to %2")
                                                                .arg(time, QDir::toNativeSeparators(output)));
            });
            connect(task, SIGNAL(signalRenderingAborted(QString)), m_renderProgressDialog, SLOT(close()));
            connect(task, SIGNAL(signalRenderingAborted(QString)), this, SLOT(slotRenderingAborted(QString)));
            connect(task, &RenderTask_sV::signalRenderingStopped, m_renderProgressDialog, [this](const QString &time) {
                m_renderProgressDialog->slotAborted(tr("Rendering stopped after %1.").arg(time));
            });
            // Direct: the render loop has no event loop to receive queued calls (spec 006, 6b)
            connect(m_renderProgressDialog, SIGNAL(signalAbortTask()), task, SLOT(slotStopRendering()), Qt::DirectConnection);
            //connect(this, SIGNAL(signalRendererContinue()), task, SLOT(slotContinueRendering()), Qt::UniqueConnection);
            
            connect(task, SIGNAL(workFlowRequested()), &m_rendererThread, SLOT(start()));
            connect(&m_rendererThread, SIGNAL(started()), task, SLOT(slotContinueRendering()));
 
            // The task ends with exactly one of finished, stopped, or aborted (failed).
            for (const char *endSignal : { SIGNAL(signalRenderingFinished(QString)),
                                           SIGNAL(signalRenderingStopped(QString)),
                                           SIGNAL(signalRenderingAborted(QString)) }) {
                connect(task, endSignal, &m_rendererThread, SLOT(quit()));
                connect(task, endSignal, task, SLOT(deleteLater()));
            }
             
            //connect(&m_rendererThread, &QThread::finished, task, &QObject::deleteLater);
            // let's start
            m_rendererThread.wait(); // If the thread is not running, this will immediately return.
            
            m_renderProgressDialog->show();
            
            //emit signalRendererContinue();
            //m_rendererThread.exec ();
            m_rendererThread.start();
            task->requestWork();
        }
    }
}

void MainWindow::slotRenderingAborted(QString message)
{
    QMessageBox(QMessageBox::Warning, tr("Error"), message, QMessageBox::Ok).exec();
}

void MainWindow::slotNewFrameSourceTask(const QString taskDescription, int taskSize)
{
    // The project stays usable: progress in the status bar, no dialog (spec 004)
    m_previewProgress->setMaximum(qMax(1, taskSize));
    m_previewProgress->setValue(0);
    m_previewProgress->show();
    statusBar()->showMessage(taskDescription, 3000);
}
void MainWindow::slotFrameSourceProgress(int done)
{
    m_previewProgress->setValue(done);
}
void MainWindow::slotFrameSourceTasksFinished()
{
    m_previewProgress->hide();
    const QString error = m_project->frameSource()->proxyError();
    if (!error.isEmpty()) {
        statusBar()->showMessage(tr("The preview could not be prepared: %1").arg(error));
    }
}

/**
 *  Opens the flow editor in its own window, so that it can be placed on another screen (#190)
 */
void MainWindow::slotShowFlowEditWindow()
{
    FlowEditWindow *window = new FlowEditWindow();
    window->setAttribute(Qt::WA_DeleteOnClose);
    if (m_project != nullptr) {
        // Edited flow (spec 005): flow/orig or flow/small, exported via the canvas context menu
        window->setOpenDirectory(m_project->flowSource()->flowPath(0, 1, m_project->preferences()->renderFrameSize())
                                 .section('/', 0, -2));
    }
    window->show();
}

/**
 *  display/hide the debug window
 */
void MainWindow::slotShowDebugWindow(bool set)
{
    qDebug() << "slotShowDebugWindow " << set;
    
    if (set)
    	logBrowser->show();
    else
    	logBrowser->hide();
#if 0
    // dock it
    QDockWidget *m_wflowMonitorDock = new QDockWidget(tr("Flow monitor"), this);
    m_wflowMonitorDock->setWidget(m_canvas);
    m_wflowMonitorDock->setObjectName("flowMonitor");
    addDockWidget(Qt::TopDockWidgetArea, m_wflowMonitorDock);
#endif 

}
