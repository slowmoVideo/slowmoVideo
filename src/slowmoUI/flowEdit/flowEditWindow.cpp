/*
The flow editor is a user interface for editing slowmoVideo's Optical Flow files.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "flowEditWindow.h"
#include "ui_flowEditWindow.h"


#include <QtCore>
#include <QObject>
#include <QMainWindow>
#include <QtWidgets>
#include <QSettings>

#include <QtCore/QDebug>
#include <QFileDialog>
#include <QMessageBox>

#include "flowEditCanvas.h"
#include "shortcutListDialog.h"

#define MAX_SEARCH_SHIFT 500

FlowEditWindow::FlowEditWindow(const QString &flowFile, QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::FlowEditWindow),
    m_cs(this)
{
    ui->setupUi(this);

    restoreGeometry(m_settings.value("flowEdit/geometry").toByteArray());
    restoreState(m_settings.value("flowEdit/windowState").toByteArray());

    m_canvas = new FlowEditCanvas(this);
    setCentralWidget(m_canvas);
    m_canvas->setAmplification(m_settings.value("flowEdit/amplify", 1.0).toFloat());

    m_cs.addShortcut("o", OPEN, "Open flow file");
    m_cs.addShortcut("s-s", SAVE, "Save");
    m_cs.addShortcut("j", PREV, "Previous file");
    m_cs.addShortcut("k", NEXT, "Next file");
    //m_cs.addShortcut("b-1", BOOST1, "No amplification");
    //m_cs.addShortcut("b-2", BOOST2, "Low amplification");
    //m_cs.addShortcut("b-3", BOOST3, "High amplification (details best visible)");
    m_cs.addShortcut("q-q", QUIT, "Quit");
    m_cs.addShortcut("h-h", HELP, "Show shortcut dialog");

    ui->actionQuit->setShortcut(QKeySequence("Ctrl+Q"));
    ui->actionOpen->setShortcut(QKeySequence("Ctrl+O"));
    ui->actionSave->setShortcut(QKeySequence("Ctrl+S"));
    ui->actionPrev->setShortcut(QKeySequence("Ctrl+Left"));
    ui->actionNext->setShortcut(QKeySequence("Ctrl+Right"));
    ui->actionShortcuts->setShortcut(QKeySequence("F1"));

    connect(ui->actionQuit, SIGNAL(triggered()), this, SLOT(close()));
    connect(ui->actionOpen, SIGNAL(triggered()), this, SLOT(slotOpenFlow()));
    connect(ui->actionSave, SIGNAL(triggered()), this, SLOT(slotSaveFlow()));
    connect(ui->actionNext, SIGNAL(triggered()), this, SLOT(slotNextFile()));
    connect(ui->actionPrev, SIGNAL(triggered()), this, SLOT(slotPrevFile()));
    connect(ui->actionShortcuts, SIGNAL(triggered()), this, SLOT(slotShowShortcuts()));
    connect(&m_cs, SIGNAL(signalShortcutUsed(int)), this, SLOT(slotShortcutUsed(int)));


    updateTitle();
    if (!flowFile.isEmpty()) {
        loadFlow(flowFile);
    } else if (QFileInfo(m_settings.value("flowEdit/prevFlowFile", "").toString()).isFile()) {
        loadFlow(m_settings.value("flowEdit/prevFlowFile", "").toString());
    }
    if (m_lastFlowFile.isEmpty()) {
        statusBar()->showMessage(tr("Open a flow file (.sVflow) with File → Open (Ctrl+O). "
                                    "The flow files of a project are in its cache folder."));
    }

    qDebug() << "Shortcut list: " << m_cs.shortcutList();
}

FlowEditWindow::~FlowEditWindow()
{
    delete ui;
}

const CombinedShortcuts& FlowEditWindow::shortcuts() const
{
    return m_cs;
}

void FlowEditWindow::updateTitle()
{
    QString file = m_lastFlowFile;
    if (file.length() == 0) {
        file = tr("No file");
    }
    setWindowTitle(tr("%1 – Flow Editor").arg(file));
}

void FlowEditWindow::closeEvent(QCloseEvent *e)
{
    m_settings.setValue("flowEdit/geometry", saveGeometry());
    m_settings.setValue("flowEdit/windowState", saveState());
    if (m_lastFlowFile.length() > 0) {
        m_settings.setValue("flowEdit/prevFlowFile", m_lastFlowFile);
    }
    m_settings.setValue("flowEdit/amplify", m_canvas->amplification());
    QMainWindow::closeEvent(e);
}

QString FlowEditWindow::nextFilename(QString originalName, int shift) const
{
    if (false) {
        QStringList parts;
        static const QRegularExpression e("(\\d+)");
        int min = originalName.indexOf("_");
        int pos = 0;
        int prevPos = 0;
        QRegularExpressionMatch m;
        while ((m = e.match(originalName, pos)).hasMatch()) {
            pos = m.capturedStart();
            parts << originalName.mid(prevPos, pos-prevPos);

            if (pos > min) {
                parts << QVariant(m.captured(1).toInt()+shift).toString();
            } else {
                parts << m.captured(1);
            }

            pos += m.capturedLength();
            prevPos = pos;
        }
        parts << originalName.mid(prevPos);
        return parts.join("");
    } else {
        QStringList filters;
        filters << "*.sVflow";

        QDir dir(QFileInfo(originalName).absolutePath());
        QStringList filenames = dir.entryList(filters, QDir::Files | QDir::Readable, QDir::Name);

        QString current = QFileInfo(originalName).fileName();
        QString next;
        if (filenames.contains(current)) {
            int index = filenames.indexOf(current);
            if (filenames.size() > index+shift && index+shift >= 0) {
                next = QFileInfo(originalName).absolutePath() + "/" + filenames[index+shift];
            } else {
                qDebug() << "No file in this direction";
            }
        } else {
            qDebug() << filenames;
        }

        return next;
    }
}

void FlowEditWindow::loadFlow(QString filename)
{
    if (!QFileInfo(filename).isFile()) {
        QMessageBox::warning(this, tr("Flow Editor"), tr("The flow file %1 does not exist.").arg(filename));
        return;
    }
    try {
        m_canvas->slotLoadFlow(filename);
    } catch (std::exception &err) {
        QMessageBox::warning(this, tr("Flow Editor"), tr("Could not read the flow file %1:\n%2")
                             .arg(filename, QString::fromStdString(err.what())));
        return;
    }
    m_lastFlowFile = QFileInfo(filename).absoluteFilePath();
    updateTitle();
}

void FlowEditWindow::slotOpenFlow()
{
    QFileDialog dialog(this, tr("Open flow file"));
    dialog.setAcceptMode(QFileDialog::AcceptOpen);
    dialog.setFileMode(QFileDialog::ExistingFile);
    dialog.setNameFilter(tr("Flow files (*.sVflow)"));
    if (!m_openDirectory.isEmpty() && QFileInfo(m_openDirectory).isDir()) {
        dialog.setDirectory(m_openDirectory);
    } else if (m_settings.value("flowEdit/lastFlowDir", "").toString().length() > 0) {
        dialog.setDirectory(m_settings.value("flowEdit/lastFlowDir", "").toString());
    }
    if (dialog.exec() == QDialog::Accepted) {
        m_settings.setValue("flowEdit/lastFlowDir", QFileInfo(dialog.selectedFiles().at(0)).absolutePath());
        loadFlow(dialog.selectedFiles().at(0));
        statusBar()->showMessage("Loaded " + m_lastFlowFile, 3000);
    }
}

void FlowEditWindow::slotSaveFlow()
{
    statusBar()->showMessage(tr("Saving …"), 3000);
    try {
        m_canvas->slotSaveFlow();
    } catch (std::exception &err) {
        QMessageBox::warning(this, tr("Flow Editor"), tr("Could not save the flow file %1:\n%2")
                             .arg(m_lastFlowFile, QString::fromLocal8Bit(err.what())));
        return;
    }
    statusBar()->showMessage(tr("Saved %1").arg(m_lastFlowFile), 3000);
}

void FlowEditWindow::slotNextFile()
{
    slotChangeFile(+1);
}

void FlowEditWindow::slotPrevFile()
{
    slotChangeFile(-1);
}

void FlowEditWindow::slotChangeFile(int shift)
{
    for (int i = 1; i < MAX_SEARCH_SHIFT; i++) {
        QString name = nextFilename(m_lastFlowFile, i*shift);
        if (QFileInfo(name).exists()) {
            loadFlow(name);
            return;
        }
    }
    QMessageBox::warning(this, "File not found", QString("The flow file %1 does not exist.\n\n "
                                                         "I even searched %2 steps for a file in this direction, "
                                                         "and still did not find a file.")
                         .arg(nextFilename(m_lastFlowFile, shift)).arg(MAX_SEARCH_SHIFT), QMessageBox::Ok);
}

void FlowEditWindow::amplify(float val)
{
    m_canvas->setAmplification(val);
    statusBar()->showMessage(QString("Setting visual amplification to %1").arg(val), 3000);
}

void FlowEditWindow::slotShortcutUsed(int id)
{
/*
    if (id == BOOST1) {
        qDebug() << "Amplify 1";
        amplify(1);
    } else if (id == BOOST2) {
        qDebug() << "Amplify 2";
        amplify(3);
    } else if (id == BOOST3) {
        qDebug() << "Amplify 3";
        amplify(9);
    } else 
    */
    if (id == PREV) {
        slotPrevFile();
    } else if (id == NEXT) {
        slotNextFile();
    } else if (id == OPEN) {
        slotOpenFlow();
    } else if (id == SAVE) {
        slotSaveFlow();
    } else if (id == HELP) {
        slotShowShortcuts();
    } else if (id == QUIT) {
        close();
    } else {
        qDebug() << "Shortcut with ID " << id << " has no action!";
        Q_ASSERT(false);
    }
}

void FlowEditWindow::slotShowShortcuts()
{
    ShortcutListDialog dialog(this);
    dialog.exec();
}
