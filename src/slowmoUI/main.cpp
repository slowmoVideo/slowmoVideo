/*
slowmoVideo creates slow-motion videos with optical flow.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include <QApplication>
#include <QCommandLineParser>
#include <QPointer>
#include <QtCore/QTranslator>
#include <QtCore/QDebug>

#include <iostream>

#ifdef __GLIBC__
#include <malloc.h>
#endif

#include "opencv2/core/version.hpp"

#include "lib/defs_sV.hpp"
#include "mainwindow.h"
#include "logbrowserdialog.h"
#include "flowEdit/flowEditWindow.h"
#include "render/renderCommand.h"

QPointer<LogBrowserDialog> logBrowser;

/**
 * Message handler; see https://doc.qt.io/qt-6/qtlogging.html#qInstallMessageHandler
 */
void myMessageOutput(QtMsgType type, const QMessageLogContext &, const QString &msg) {
    if (logBrowser) {
        logBrowser->outputMessage(type, msg);
    }
}

namespace {

void setApplicationInfo()
{
    // The settings file keeps its name from the time the GUI was called slowmoUI
    QCoreApplication::setOrganizationName("Granjow");
    QCoreApplication::setOrganizationDomain("granjow.net");
    QCoreApplication::setApplicationName("slowmoUI");
    QCoreApplication::setApplicationVersion(Version_sV::version);
}

const char *commandsHelp =
        "Commands:\n"
        "  (none)                       Start the GUI, optionally with a project.\n"
        "  render <project> [options]   Render a project without the GUI.\n"
        "                               See: slowmoVideo render --help\n"
        "  flowedit [<file.sVflow>]     Open the flow editor.";

/// Options of the GUI and the flow editor
struct GuiOptions {
    QString command;     ///< empty or "flowedit"
    QString file;        ///< project or flow file
    QString language;
    bool logToStdout = true;
};

/// Parses the arguments; prints help or version and exits if they ask for it.
/// \c process() needs only a QCoreApplication, so --help works without a display.
GuiOptions parseGuiOptions(const QStringList &arguments)
{
    QCommandLineParser parser;
    parser.setApplicationDescription(QString(
        "slowmoVideo creates slow-motion videos with optical flow.\n\n%1").arg(commandsHelp));
    parser.addHelpOption();
    // Own version option: the application name stays slowmoUI for the settings file
    QCommandLineOption optVersion({"v", "version"}, "Displays version information.");
    parser.addPositionalArgument("project", "Project (.sVproj) to open, or a command (render, flowedit).", "[<project>|<command>]");
    QCommandLineOption optLanguage("language", "User interface language: de, en, fr, it or nl.", "code");
    QCommandLineOption optNoStdout("no-stdout", "Show the log in the log window (View menu) instead of on stdout.");
    parser.addOptions({ optVersion, optLanguage, optNoStdout });
    parser.process(arguments);
    if (parser.isSet(optVersion)) {
        std::cout << "slowmoVideo " << Version_sV::version.toStdString() << std::endl;
        ::exit(0);
    }

    GuiOptions options;
    QStringList positional = parser.positionalArguments();
    if (!positional.isEmpty() && positional.first() == "flowedit") {
        options.command = positional.takeFirst();
    }
    if (positional.size() > 1) {
        std::cerr << "Only one file can be opened." << std::endl;
        ::exit(2);
    }
    options.file = positional.value(0);
    options.language = parser.value(optLanguage);
    options.logToStdout = !parser.isSet(optNoStdout);
    return options;
}

bool asksForHelp(int argc, char *argv[])
{
    for (int i = 1; i < argc; i++) {
        const QString arg(argv[i]);
        if (arg == "-h" || arg == "--help" || arg == "--help-all" || arg == "-v" || arg == "--version"
                || arg == "-?") {
            return true;
        }
    }
    return false;
}

}

int main(int argc, char *argv[]) {

#ifdef __GLIBC__
    // Frames and flow fields (8–17 MB each) are allocated and freed all the time. glibc raises its
    // mmap threshold after the first such free and then keeps freed blocks in the heap, so the
    // process grows several hundred MB beyond the memory cache budget. A fixed threshold returns
    // them to the system (spec 005, 5b).
    mallopt(M_MMAP_THRESHOLD, 1024 * 1024);
#endif

    const QString command = argc > 1 ? QString(argv[1]) : QString();

    if (command == "render") {
        // Renders without a display
        QCoreApplication app(argc, argv);
        setApplicationInfo();
        QStringList arguments = app.arguments();
        arguments.removeAt(1);
        return RenderCommand::run(arguments);
    }

    if (asksForHelp(argc, argv)) {
        QCoreApplication app(argc, argv);
        setApplicationInfo();
        parseGuiOptions(app.arguments());   // prints and exits
        return 0;
    }

    QApplication app(argc, argv);
    setApplicationInfo();
    QApplication::setApplicationDisplayName("slowmoVideo");
    QApplication::setDesktopFileName("slowmoVideo");
    const GuiOptions options = parseGuiOptions(app.arguments());

    if (!options.language.isEmpty()) {
        const QLocale locale(options.language);
        if (locale.language() == QLocale::C) {
            std::cerr << "Unknown language: " << options.language.toStdString() << std::endl;
        } else {
            QLocale::setDefault(locale);
        }
    }

    // Setup debug output system.
    logBrowser = new LogBrowserDialog;
    if (options.logToStdout) {
        myMessageOutput(QtInfoMsg, QMessageLogContext(), "Log is going to stdout.");
    } else {
        qInstallMessageHandler(myMessageOutput);
    }

    qDebug() << QApplication::arguments();
    qDebug() << "threading info : " << QThread::idealThreadCount();
    qDebug() << "OpenCV version: " << CV_MAJOR_VERSION << "."
             << CV_MINOR_VERSION << "." << CV_SUBMINOR_VERSION;

    // Load the translation for the UI language from the resources (:/i18n/slowmoVideo_<lang>.qm)
    QTranslator translator;
    if (translator.load(QLocale(), "slowmoVideo", "_", ":/i18n")) {
        QApplication::installTranslator(&translator);
    }

    int result;
    if (options.command == "flowedit") {
        FlowEditWindow w(options.file);
        w.show();
        result = QApplication::exec();
    } else {
        QString projectPath;
        if (!options.file.isEmpty()) {
            QFileInfo info(options.file);
            if (info.isFile() && info.isReadable()) {
                projectPath = info.absoluteFilePath();
                qDebug() << "Loading project: " << projectPath;
            } else {
                std::cerr << "Cannot open " << options.file.toStdString() << ": no such file." << std::endl;
            }
        }
        MainWindow w(projectPath);
        w.show();
        result = QApplication::exec();
    }

    qDebug() << "application exec return result =" << result;
    delete logBrowser;
    return result;
}
