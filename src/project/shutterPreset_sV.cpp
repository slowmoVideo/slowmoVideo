/*
This file is part of slowmoVideo.

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "shutterPreset_sV.h"

#include <QtCore/QRegularExpression>

const QString ShutterPreset_sV::marker("// slowmoVideo preset: ");

QList<ShutterPreset_sV::Preset> ShutterPreset_sV::presets()
{
    return { Off, Film180, Long360, Trail };
}

QString ShutterPreset_sV::key(Preset preset)
{
    switch (preset) {
    case Film180: return "film180";
    case Long360: return "long360";
    case Trail: return "trail";
    case Off:
    case Custom:
        break;
    }
    return QString();
}

QString ShutterPreset_sV::name(Preset preset)
{
    switch (preset) {
    case Off: return tr("Off");
    case Film180: return tr("Film look (180° shutter)");
    case Long360: return tr("Long exposure (360°)");
    case Trail: return tr("Trail");
    case Custom: return tr("Custom …");
    }
    return QString();
}

QString ShutterPreset_sV::description(Preset preset)
{
    switch (preset) {
    case Off:
        return tr("No motion blur; each frame is sharp. Right for slow motion.");
    case Film180:
        return tr("The shutter is open for half of each frame, like a film camera: natural motion blur "
                  "when the video is sped up or played at normal speed.");
    case Long360:
        return tr("The shutter is open for the whole frame: smooth, strong motion blur, e.g. for time-lapse.");
    case Trail:
        return tr("Exposes two frames and fades out the older moments, so that moving objects leave a trail.");
    case Custom:
        return tr("A shutter function written in JavaScript; see Advanced.");
    }
    return QString();
}

double ShutterPreset_sV::length(Preset preset)
{
    switch (preset) {
    case Film180: return 0.5;
    case Long360: return 1;
    case Trail: return 2;
    case Off:
    case Custom:
        break;
    }
    return 0;
}

QString ShutterPreset_sV::code(Preset preset, double sourceFps)
{
    if (preset == Off || preset == Custom) {
        return QString();
    }
    return QString("%1%2\n"
                   "// %3 frame interval(s). The value times fps (render frame rate) is the blur length in\n"
                   "// source frames; %4 is the frame rate of the source.\n"
                   "return %3 * dy * %4 / fps;")
            .arg(marker, key(preset)).arg(length(preset)).arg(sourceFps, 0, 'g', 10);
}

ShutterPreset_sV::Preset ShutterPreset_sV::fromCode(const QString &code)
{
    const QString firstLine = code.trimmed().section('\n', 0, 0).trimmed();
    if (!firstLine.startsWith(marker)) {
        return Custom;
    }
    const QString name = firstLine.mid(marker.size()).trimmed();
    for (Preset preset : presets()) {
        if (preset != Off && key(preset) == name) {
            return preset;
        }
    }
    return Custom;
}

float ShutterPreset_sV::weight(Preset preset, float s)
{
    if (preset == Trail) {
        // Linear fade from the newest moment (1) to the oldest (0.05)
        return 0.05f + 0.95f * qBound(0.f, s, 1.f);
    }
    return 1;
}

QVector<float> ShutterPreset_sV::weightsOverInterval(Preset preset, int samples, double intervals)
{
    QVector<float> weights(samples, 0.f);
    const double open = length(preset);
    for (int i = 0; i < samples; i++) {
        const double pos = (i + .5) / samples * intervals; // in frame intervals from the output frame
        if (pos < open) {
            weights[i] = weight(preset, float(pos / open));
        }
    }
    return weights;
}
