/*
slowmoVideo creates slow-motion videos from normal-speed videos.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef VIDEOINFO_SV_H
#define VIDEOINFO_SV_H

#include "defs_sV.h"

/**
  Reads video information (number of frames, fps, resolution, etc.) from a video file.
  */
VideoInfoSV getInfo(const char filename[]);

class QString;
/**
  Parses the output of ffmpeg -i <file> -f null /dev/null (stderr) as used by getInfo().
  */
VideoInfoSV parseVideoInfo(const QString &ffmpegOutput);

#endif //VIDEOINFO_SV_H
