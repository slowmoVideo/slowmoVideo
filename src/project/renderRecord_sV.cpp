/*
This file is part of slowmoVideo.

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "renderRecord_sV.h"
#include "project_sV.h"
#include "projectPreferences_sV.h"
#include "renderTask_sV.h"
#include "exportVideoRenderTarget.h"
#include "abstractFrameSource_sV.h"
#include "motionBlur_sV.h"
#include "nodeList_sV.h"
#include "shutterFunction_sV.h"
#include "shutterFunctionList_sV.h"
#include "../media/mediaRemux_sV.h"
#include "../media/mediaSink_sV.h"

#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTextStream>

QString RenderRecord_sV::path(const Project_sV *project)
{
    return project->projectCacheDir().filePath("render.json");
}

RenderRecord_sV RenderRecord_sV::load(const Project_sV *project)
{
    RenderRecord_sV record;
    QFile file(path(project));
    if (!file.open(QIODevice::ReadOnly)) {
        return record;
    }
    const QJsonObject o = QJsonDocument::fromJson(file.readAll()).object();
    record.output = o.value("output").toString();
    record.hash = o.value("hash").toString();
    record.framesWritten = o.value("framesWritten").toInt();
    record.framesTotal = o.value("framesTotal").toInt();
    record.complete = o.value("complete").toBool();
    return record;
}

bool RenderRecord_sV::save(const Project_sV *project) const
{
    QJsonObject o;
    o.insert("output", output);
    o.insert("hash", hash);
    o.insert("framesWritten", framesWritten);
    o.insert("framesTotal", framesTotal);
    o.insert("complete", complete);
    QDir().mkpath(project->projectCacheDir().absolutePath());
    QSaveFile file(path(project));
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    file.write(QJsonDocument(o).toJson());
    return file.commit();
}

QString RenderRecord_sV::settingsHash(RenderTask_sV *task, const QString &codec, const QString &codecOptions)
{
    Project_sV *project = task->project();
    QString text;
    QTextStream s(&text);
    s.setRealNumberPrecision(17);
    s << "slowmoVideo render 1\n";
    s << "source " << project->frameSource()->fingerprint() << "\n";
    const NodeList_sV *nodes = project->nodes();
    for (int i = 0; i < nodes->size(); i++) {
        const Node_sV &n = nodes->at(i);
        s << "node " << n.x() << " " << n.y() << " " << n.leftNodeHandle().x() << " " << n.leftNodeHandle().y()
          << " " << n.rightNodeHandle().x() << " " << n.rightNodeHandle().y() << " " << int(n.leftCurveType())
          << " " << int(n.rightCurveType()) << " " << n.shutterFunctionID() << "\n";
        ShutterFunction_sV *f = project->shutterFunctions()->function(n.shutterFunctionID());
        if (f != nullptr) {
            s << "shutter " << f->function() << "\n";
        }
    }
    for (const Tag_sV &tag : *project->tags()) {
        s << "tag " << tag.time() << " " << int(tag.axis()) << " " << tag.description() << "\n";
    }
    const RenderPreferences_sV &prefs = task->renderPreferences();
    s << "section " << task->timeStart() << " " << task->timeEnd() << "\n";
    s << "fps " << prefs.fps().num << "/" << prefs.fps().den << "\n";
    s << "size " << int(prefs.size) << "\n";
    s << "interpolation " << int(prefs.interpolation) << "\n";
    s << "motionblur " << int(prefs.motionblur) << " " << project->motionBlur()->slowmoSamples()
      << " " << project->motionBlur()->maxSamples() << "\n";
    s << "codec " << MediaSink_sV::presetId(MediaSink_sV::presetFromId(codec)) << " " << codecOptions << "\n";
    s.flush();
    return QString::fromLatin1(QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha1).toHex());
}

RenderRecord_sV::Resume RenderRecord_sV::resumeState(RenderTask_sV *task)
{
    Resume state;
    auto *target = dynamic_cast<exportVideoRenderTarget *>(task->renderTarget());
    if (target == nullptr) {
        return state;
    }
    const QString output = QFileInfo(target->targetFile()).absoluteFilePath();
    if (!QFileInfo::exists(output)) {
        return state;
    }
    const RenderRecord_sV record = load(task->project());
    if (record.output != output) {
        return state; // no earlier render of this project into this file
    }
    state.framesTotal = task->framesTotal();
    if (record.complete) {
        state.reason = tr("The earlier render into this file was completed.");
        return state;
    }
    if (record.hash != settingsHash(task, target->vcodec(), target->codecOptions())) {
        state.reason = tr("The earlier render cannot be continued: the curve or the render settings changed since.");
        return state;
    }
    try {
        state.framesDone = int(qMin<int64_t>(MediaRemux_sV::completeFrames(output), state.framesTotal));
        if (state.framesDone > 0) {
            // The same encoder settings must give the same codec parameters, or the parts cannot be joined
            QTemporaryDir dir;
            const QString probe = dir.filePath("probe." + QFileInfo(output).suffix());
            QString why;
            if (!target->canAppendTo(output, probe, &why)) {
                state.reason = why;
                return state;
            }
        }
    } catch (Error_sV &err) {
        state.reason = tr("The earlier render cannot be continued: the file cannot be read (%1).").arg(err.message());
        return state;
    }
    if (state.framesDone == 0) {
        state.reason = tr("The earlier render cannot be continued: the file holds no complete frames.");
        return state;
    }
    state.possible = true;
    return state;
}
