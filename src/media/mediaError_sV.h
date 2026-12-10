/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef MEDIAERROR_SV_H
#define MEDIAERROR_SV_H

#include "lib/defs_sV.hpp"

/**
  An error of libav or of a media file (spec 004, R6): the message names the operation,
  the file and the libav error text.
  */
class MediaError_sV : public Error_sV
{
public:
    explicit MediaError_sV(const QString &message) : Error_sV(message) {}

    /// "<operation> failed for <file>: <av_strerror(code)>"
    static MediaError_sV fromAv(const QString &operation, const QString &file, int avError);
};

#endif // MEDIAERROR_SV_H
