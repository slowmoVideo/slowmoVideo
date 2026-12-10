/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "renderCommand.h"

#include "media/mediaSink_sV.h"
#include "project/project_sV.h"
#include "project/projectPreferences_sV.h"
#include "project/xmlProjectRW_sV.h"
#include "project/renderTask_sV.h"
#include "project/renderRecord_sV.h"
#include "project/videoFrameSource_sV.h"
#include "project/abstractFlowSource_sV.h"
#include "lib/defs_sV.hpp"

#include <QtCore/QCommandLineParser>
#include <QtCore/QCoreApplication>
#include <QtCore/QElapsedTimer>
#include <QtCore/QEventLoop>
#include <QtCore/QFileInfo>
#include <QtCore/QTemporaryDir>

#include <csignal>
#include <cstdio>
#include <iostream>

namespace {

RenderTask_sV *runningTask = nullptr;
int interrupts = 0;

void onSigint(int)
{
    if (interrupts++ == 0 && runningTask != nullptr) {
        // Ends the render loop after the current frame; a second Ctrl+C kills the program.
        runningTask->slotStopRendering();
        return;
    }
    std::_Exit(130);
}

bool verbose = false;

/// Debug output of the project classes is only shown with --verbose
void messageHandler(QtMsgType type, const QMessageLogContext &, const QString &msg)
{
    if (type == QtDebugMsg || type == QtInfoMsg) {
        if (verbose) {
            std::cerr << msg.toStdString() << std::endl;
        }
        return;
    }
    std::cerr << msg.toStdString() << std::endl;
}

void print(const QString &line)
{
    std::cout << line.toStdString() << std::endl;
}

/// Prints progress lines, at most one per second
class ProgressPrinter
{
public:
    void task(const QString &desc, int size) {
        m_size = size;
        m_timer.invalidate();
        print(desc);
    }
    void item(const QString &desc) {
        if (!m_timer.isValid() || m_timer.elapsed() >= 1000) {
            m_timer.start();
            print("  " + desc);
        }
    }
    void progress(int value) {
        if (!m_timer.isValid() || m_timer.elapsed() >= 1000) {
            m_timer.start();
            print(QString("  %1 / %2").arg(value).arg(m_size));
        }
    }
private:
    QElapsedTimer m_timer;
    int m_size = 0;
};

struct Usage : Error_sV {
    explicit Usage(const QString &msg) : Error_sV(msg) {}
};

InterpolationType parseInterpolation(const QString &name)
{
    bool ok = false;
    const InterpolationType type = interpolationFromName(name, &ok);
    if (!ok) {
        throw Usage(QObject::tr("Unknown interpolation \"%1\"; use one of: fast, blend, nearest").arg(name));
    }
    return type;
}

MotionblurType parseMotionBlur(const QString &name)
{
    if (name == "stack") { return MotionblurType_Stacking; }
    if (name == "nearest") { return MotionblurType_Nearest; }
    throw Usage(QObject::tr("Unknown motion blur \"%1\"; use one of: stack, nearest").arg(name));
}

double parseNumber(const QString &option, const QString &value)
{
    bool ok = false;
    const double d = value.toDouble(&ok);
    if (!ok || d <= 0) {
        throw Usage(QObject::tr("--%1 needs a positive number, not \"%2\"").arg(option, value));
    }
    return d;
}

int render(const QStringList &arguments)
{
    QCommandLineParser parser;
    parser.setApplicationDescription(QObject::tr(
        "Renders a slowmoVideo project with the render settings stored in it "
        "(set in the GUI with Project → Render). The options override them; "
        "they are not saved in the project.\n\n"
        "Without a project, --input renders a video at a constant speed."));
    parser.addHelpOption();
    parser.addPositionalArgument("project", QObject::tr("Project file (.sVproj)"), "[<project>]");

    QCommandLineOption optVideo("video", QObject::tr("Render to this video file."), "file");
    QCommandLineOption optCodec("codec", QObject::tr("Video codec: h264, hevc, hevc10, prores or ffv1 (default: from the project, else h264)."), "codec");
    QCommandLineOption optCodecOptions("codec-options", QObject::tr(
        "Encoder options on top of the codec preset, e.g. crf=16:preset=slow."), "options");
    QCommandLineOption optImages("images", QObject::tr("Render an image sequence into this folder."), "folder");
    QCommandLineOption optPattern("pattern", QObject::tr("File name of the images, %1 is the frame number (default: rendered-%1.png)."), "pattern");
    QCommandLineOption optSkip("skip-existing", QObject::tr("Images: keep frames that exist and render only the missing ones."));
    QCommandLineOption optDepth("depth", QObject::tr("Images: bits per channel, 8 or 16 (16 for PNG and TIFF)."), "bits");
    QCommandLineOption optFps("fps", QObject::tr("Output frame rate, e.g. 25, 29.97 or 30000/1001."), "fps");
    QCommandLineOption optSize("size", QObject::tr("Frame size: original or small."), "size");
    QCommandLineOption optThreads("threads", QObject::tr("Number of frames rendered in parallel (default: one per core)."), "n");
    QCommandLineOption optInterpolation("interpolation", QObject::tr(
        "Interpolation: fast (optical flow), blend or nearest."), "type");
    QCommandLineOption optMotionBlur("motion-blur", QObject::tr("Motion blur: stack or nearest."), "type");
    QCommandLineOption optStart("start", QObject::tr(
        "Start of the rendered section: t:<seconds>, f:<frame>, p:<percent>%, l:<tag>, :start, :end."), "time");
    QCommandLineOption optEnd("end", QObject::tr("End of the rendered section, like --start."), "time");
    QCommandLineOption optInput("input", QObject::tr("Without a project: the video to slow down."), "video");
    QCommandLineOption optSpeed("speed", QObject::tr("With --input: playback speed, e.g. 0.25 for 4× slower (default: 0.5)."), "factor");
    QCommandLineOption optResume("resume", QObject::tr(
        "Video: continue an earlier render of the same project into the same file that was "
        "interrupted, if the curve and the render settings are unchanged; otherwise start again."));
    QCommandLineOption optVerbose("verbose", QObject::tr("Show debug output."));
    parser.addOptions({ optVideo, optCodec, optCodecOptions, optImages, optPattern, optSkip, optDepth, optFps, optSize, optThreads,
                        optInterpolation, optMotionBlur, optStart, optEnd, optInput, optSpeed,
                        optResume, optVerbose });

    // Before parsing: Error_sV logs its message with qDebug
    verbose = arguments.contains("--verbose");
    qInstallMessageHandler(messageHandler);

    if (!parser.parse(arguments)) {
        throw Usage(parser.errorText());
    }
    if (parser.isSet("help")) {
        const QString usage = "Usage: " + arguments.at(0);
        print(parser.helpText().replace(usage, usage + " render"));
        return 0;
    }

    const QStringList positional = parser.positionalArguments();
    if (positional.size() > 1) {
        throw Usage(QObject::tr("Only one project can be rendered at a time."));
    }
    if (positional.isEmpty() == !parser.isSet(optInput)) {
        throw Usage(QObject::tr("Give either a project file or --input <video>."));
    }
    if (parser.isSet(optVideo) && parser.isSet(optImages)) {
        throw Usage(QObject::tr("--video and --images cannot be used together."));
    }
    if (parser.isSet(optCodec)) {
        bool known;
        MediaSink_sV::presetFromId(parser.value(optCodec), &known);
        if (!known) {
            throw Usage(QObject::tr("Unknown codec %1; use h264, hevc, hevc10, prores or ffv1.").arg(parser.value(optCodec)));
        }
    }
    if (parser.isSet(optCodecOptions)) {
        try {
            MediaSink_sV::parseOptions(parser.value(optCodecOptions));
        } catch (Error_sV &err) {
            throw Usage(err.message());
        }
    }
    if (parser.isSet(optSpeed) && !parser.isSet(optInput)) {
        throw Usage(QObject::tr("--speed is only used with --input; the project's curve defines the speed."));
    }

    ProgressPrinter progress;
    QTemporaryDir tempDir;   // project folder and cache for --input, removed at the end
    Project_sV *project = nullptr;

    if (!positional.isEmpty()) {
        QString warning;
        project = XmlProjectRW_sV::loadProject(QFileInfo(positional.at(0)).absoluteFilePath(), &warning);
        if (!warning.isEmpty()) {
            std::cerr << warning.toStdString() << std::endl;
        }
    } else {
        if (!parser.isSet(optVideo) && !parser.isSet(optImages)) {
            throw Usage(QObject::tr("--input needs an output: --video <file> or --images <folder>."));
        }
        if (!tempDir.isValid()) {
            throw Error_sV(QObject::tr("Could not create a temporary folder: %1").arg(tempDir.errorString()));
        }
        const QString input = QFileInfo(parser.value(optInput)).absoluteFilePath();
        if (!QFileInfo(input).isFile()) {
            throw Error_sV(QObject::tr("The input video %1 does not exist.").arg(input));
        }
        project = new Project_sV();
        // Its cache is in the temporary folder as well, so it does not stay in the cache root.
        project->setProjectFilename(QDir(tempDir.path()).absoluteFilePath("input.sVproj"));
        project->setCacheNextToProject(true);
        project->loadFrameSource(new VideoFrameSource_sV(project, input));
        // As for new projects in the GUI: the source frame rate, 30 fps for high-frame-rate footage
        const Fps_sV *sourceFps = project->frameSource()->fps();
        project->preferences()->renderFPS() = sourceFps->fps() > 60 ? Fps_sV(30, 1) : *sourceFps;
    }
    QScopedPointer<Project_sV> projectOwner(project);

    // Frames are decoded while rendering (spec 004); nothing to extract first.

    if (parser.isSet(optInput)) {
        const double speed = parser.isSet(optSpeed) ? parseNumber("speed", parser.value(optSpeed)) : 0.5;
        const qreal duration = project->frameSource()->maxTime();
        project->nodes()->add(Node_sV(0, 0));
        project->nodes()->add(Node_sV(duration / speed, duration));
    }

    // Options override the project's render settings
    ProjectPreferences_sV *prefs = project->preferences();
    if (parser.isSet(optVideo)) {
        prefs->renderTarget() = "video";
        prefs->videoFilename() = QFileInfo(parser.value(optVideo)).absoluteFilePath();
    }
    if (parser.isSet(optCodec)) {
        prefs->videoCodec() = MediaSink_sV::presetId(MediaSink_sV::presetFromId(parser.value(optCodec)));
    }
    if (parser.isSet(optCodecOptions)) {
        prefs->videoCodecOptions() = parser.value(optCodecOptions);
    }
    if (parser.isSet(optImages)) {
        prefs->renderTarget() = "images";
        prefs->imagesOutputDir() = QFileInfo(parser.value(optImages)).absoluteFilePath();
        prefs->imagesFilenamePattern() = "rendered-%1.png";
    }
    if (parser.isSet(optPattern)) {
        prefs->imagesFilenamePattern() = parser.value(optPattern);
    }
    if (parser.isSet(optSkip)) {
        prefs->imagesSkipExisting() = true;
    }
    if (parser.isSet(optDepth)) {
        const QString bits = parser.value(optDepth);
        if (bits != "8" && bits != "16") {
            throw Usage(QObject::tr("Invalid image depth \"%1\"; use 8 or 16").arg(bits));
        }
        prefs->imagesSixteenBit() = bits == "16";
    }
    if (parser.isSet(optFps)) {
        try {
            prefs->renderFPS() = parser.value(optFps).contains('/')
                    ? Fps_sV(parser.value(optFps)) : Fps_sV(float(parseNumber("fps", parser.value(optFps))));
        } catch (Error_sV &) {
            throw Usage(QObject::tr("--fps: \"%1\" is not a valid frame rate").arg(parser.value(optFps)));
        }
    }
    if (parser.isSet(optSize)) {
        const QString size = parser.value(optSize);
        if (size == "original" || size == "orig") {
            prefs->renderFrameSize() = FrameSize_Orig;
        } else if (size == "small") {
            prefs->renderFrameSize() = FrameSize_Small;
        } else {
            throw Usage(QObject::tr("--size must be original or small, not \"%1\"").arg(size));
        }
    }
    if (parser.isSet(optInterpolation)) {
        prefs->renderInterpolationType() = parseInterpolation(parser.value(optInterpolation));
    }
    if (parser.isSet(optMotionBlur)) {
        prefs->renderMotionblurType() = parseMotionBlur(parser.value(optMotionBlur));
    }
    if (parser.isSet(optStart) || parser.isSet(optEnd)) {
        prefs->renderSectionMode() = "expr";
        prefs->renderStartTime() = parser.isSet(optStart) ? parser.value(optStart) : ":start";
        prefs->renderEndTime() = parser.isSet(optEnd) ? parser.value(optEnd) : ":end";
    }
    int threads = 0;
    if (parser.isSet(optThreads)) {
        bool ok = false;
        threads = parser.value(optThreads).toInt(&ok);
        if (!ok || threads < 1) {
            throw Usage(QObject::tr("Invalid number of threads \"%1\"; use a number of 1 or more").arg(parser.value(optThreads)));
        }
    }
    QScopedPointer<RenderTask_sV> task(RenderTask_sV::fromProjectPreferences(project));
    task->renderPreferences().threads = threads;

    if (parser.isSet(optResume)) {
        if (prefs->renderTarget() == "images") {
            throw Usage(QObject::tr("--resume is for videos; image sequences use --skip-existing"));
        }
        const RenderRecord_sV::Resume resume = RenderRecord_sV::resumeState(task.data());
        if (resume.possible) {
            task->setResume(resume.framesDone);
            print(QObject::tr("Continuing the earlier render: frames 1–%1 of %2 are done.")
                  .arg(resume.framesDone).arg(resume.framesTotal));
        } else if (!resume.reason.isEmpty()) {
            print(QObject::tr("Starting again: %1").arg(resume.reason));
        } else {
            print(QObject::tr("Starting again: there is no earlier render of this project into %1.").arg(prefs->videoFilename()));
        }
    }

    if (prefs->renderTarget() != "images") {
        print(QObject::tr("Rendering %1 to %2").arg(positional.value(0, parser.value(optInput)), prefs->videoFilename()));
    } else {
        print(QObject::tr("Rendering %1 to %2/%3").arg(positional.value(0, parser.value(optInput)),
                                                     prefs->imagesOutputDir(), prefs->imagesFilenamePattern()));
    }

    bool failed = false;
    QString endMessage;
    QObject::connect(task.data(), &RenderTask_sV::signalNewTask,
                     [&progress](const QString &desc, int size) { progress.task(desc, size); });
    QObject::connect(task.data(), &RenderTask_sV::signalItemDesc,
                     [&progress](const QString &desc) { progress.item(desc); });
    QObject::connect(task.data(), &RenderTask_sV::signalRenderingFinished, [&endMessage](const QString &time) {
        endMessage = QObject::tr("Rendering finished after %1.").arg(time);
    });
    QObject::connect(task.data(), &RenderTask_sV::signalRenderingStopped, [&](const QString &time) {
        failed = true;
        endMessage = QObject::tr("Rendering stopped after %1.").arg(time);
    });
    QObject::connect(task.data(), &RenderTask_sV::signalRenderingAborted, [&](const QString &reason) {
        failed = true;
        endMessage = QObject::tr("Error: %1").arg(reason);
    });

    runningTask = task.data();
    std::signal(SIGINT, onSigint);
    task->requestWork();
    task->slotContinueRendering();   // renders in this thread and returns when done
    runningTask = nullptr;
    std::signal(SIGINT, SIG_DFL);

    if (failed) {
        std::cerr << endMessage.toStdString() << std::endl;
    } else {
        print(endMessage);
    }
    return failed ? 1 : 0;
}

}

int RenderCommand::run(const QStringList &arguments)
{
    try {
        return render(arguments);
    } catch (Usage &err) {
        std::cerr << QObject::tr("Error: %1").arg(err.message()).toStdString() << std::endl
                  << QObject::tr("See: slowmoVideo render --help").toStdString() << std::endl;
        return 2;
    } catch (Error_sV &err) {
        std::cerr << QObject::tr("Error: %1").arg(err.message()).toStdString() << std::endl;
        return 1;
    }
}
