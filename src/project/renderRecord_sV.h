/*
This file is part of slowmoVideo.

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef RENDERRECORD_SV_H
#define RENDERRECORD_SV_H

#include <QtCore/QCoreApplication>
#include <QtCore/QString>

class Project_sV;
class RenderTask_sV;

/**
  \brief Record of a video render, to continue it after a crash or a stop (spec 003 B15)

  Kept in the project cache as \c render.json: the output file, a hash of everything that changes
  the output frames, and the number of frames written so far.
  */
class RenderRecord_sV
{
    Q_DECLARE_TR_FUNCTIONS(RenderRecord_sV)
public:
    QString output;        ///< Absolute path of the video
    QString hash;          ///< settingsHash() of the render
    int framesWritten = 0; ///< Frames sent to the encoder (the file may hold fewer after a crash)
    int framesTotal = 0;
    bool complete = false;

    /// \c render.json in the project cache
    static QString path(const Project_sV *project);
    /// The record of the project; empty \c output if there is none
    static RenderRecord_sV load(const Project_sV *project);
    /// Writes the record (atomically); returns false on errors
    bool save(const Project_sV *project) const;

    /**
      Hash of the settings that change the output frames: source, curve (nodes, handles, shutter
      functions), tags, section, frame rate, size, interpolation, motion blur, codec and codec
      options. The output path is not part of it.
      */
    static QString settingsHash(RenderTask_sV *task, const QString &codec, const QString &codecOptions);

    /// Whether a video render can be continued
    struct Resume {
        bool possible = false;
        int framesDone = 0;   ///< Frames at the start of the file that are kept
        int framesTotal = 0;
        QString reason;       ///< Why it cannot be continued (empty if there is no earlier render)
    };
    /**
      Checks the record, the settings and the existing file of a video render task. Decodes the
      file to count its complete frames, so it may take a few seconds for long videos.
      */
    static Resume resumeState(RenderTask_sV *task);
};

#endif // RENDERRECORD_SV_H
