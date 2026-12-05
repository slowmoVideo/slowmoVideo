/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef MEDIAREMUX_SV_H
#define MEDIAREMUX_SV_H

#include "mediaError_sV.h"

#include <QString>
#include <cstdint>

/**
  Stream copy of rendered videos (spec 003 B15): finishing a fragmented MP4/MOV as a regular file
  with the index at the start, counting the frames of an interrupted render that can be kept,
  and joining them with the rest rendered later. No re-encoding; errors throw MediaError_sV.
  */
class MediaRemux_sV
{
public:
    /**
      Frames at the start of a video, possibly cut off by a crash, that can be kept: whole groups of
      pictures (from one keyframe to the next) that decode without errors and without gaps. The group
      after the last keyframe read is not counted, since it may be incomplete.
      */
    static int64_t completeFrames(const QString &file) noexcept(false);

    /**
      Writes the first \c frames frames of \c first (all if negative) followed by all frames of
      \c second (none if empty) to \c output by stream copy. MP4 and MOV get the index at the start
      (faststart). \c frames must end a group of pictures, as completeFrames() gives.
      Throws MediaError_sV, also if the two parts have different codec parameters.
      */
    static void join(const QString &first, int64_t frames, const QString &second, const QString &output) noexcept(false);

    /// Copies \c input into a regular file \c output (faststart for MP4 and MOV)
    static void remux(const QString &input, const QString &output) noexcept(false)
    {
        join(input, -1, QString(), output);
    }

    /**
      True if the video \c second can follow \c first by stream copy: same codec, size, pixel format,
      frame rate and codec parameters. Otherwise \c why says what differs.
      */
    static bool canJoin(const QString &first, const QString &second, QString *why = nullptr) noexcept(false);

    /// Number of frames in the file, by reading its packets (no decoding)
    static int64_t packetCount(const QString &file) noexcept(false);
};

#endif // MEDIAREMUX_SV_H
