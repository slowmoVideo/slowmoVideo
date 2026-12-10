/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef MEDIAINFO_SV_H
#define MEDIAINFO_SV_H

#include <QString>
#include <cstdint>
#include <vector>

/**
  \brief Properties of a video file, read with libavformat (spec 004, R1).
  */
struct MediaInfo_sV
{
    QString filename;
    QString codec;
    QString pixelFormat;
    int width = 0;            ///< Coded width (before rotation)
    int height = 0;
    int bitDepth = 8;         ///< Bits per colour component
    QString colorRange;       ///< "tv", "pc" or "unknown"
    QString colorSpace;       ///< e.g. "bt709"
    int rateNum = 0;          ///< Average frame rate
    int rateDen = 1;
    int realRateNum = 0;      ///< r_frame_rate (lowest rate that can represent all timestamps)
    int realRateDen = 1;
    int64_t frameCount = 0;   ///< From the frame index if probed with one, else from the header
    double duration = 0;      ///< Seconds
    int rotation = 0;         ///< 0, 90, 180 or 270 (clockwise), from the display matrix
    bool vfr = false;         ///< Variable frame rate (from the frame index)

    /// Size of the frames as displayed (rotation applied)
    int displayWidth() const { return rotation % 180 == 0 ? width : height; }
    int displayHeight() const { return rotation % 180 == 0 ? height : width; }
    double fps() const { return rateDen > 0 ? double(rateNum) / rateDen : 0; }

    /**
      Reads the properties of the best video stream. Throws MediaError_sV if the file
      cannot be opened or has no video stream. frameCount is the header value (or
      duration × rate); FrameIndex_sV gives the exact count.
      */
    static MediaInfo_sV probe(const QString &filename) noexcept(false);
};

/**
  \brief Presentation timestamp of every frame of a video stream (spec 004, R1, R3).

  Frames are addressed by their index in presentation order. Built by scanning the packets
  (no decoding) and kept in the source tier of the cache.
  */
struct FrameIndex_sV
{
    int timeBaseNum = 1;
    int timeBaseDen = 1;
    std::vector<int64_t> pts;       ///< Sorted ascending
    std::vector<uint8_t> keyframe;  ///< 1 if the frame can be decoded after a seek

    int64_t size() const { return int64_t(pts.size()); }
    /// Index of the first frame with a timestamp >= \c timestamp, or size()
    int64_t lowerBound(int64_t timestamp) const;
    /// Last keyframe at or before \c index (0 if there is none)
    int64_t keyframeBefore(int64_t index) const;
    /// True if the distance between frames varies (by more than 10 % of the median)
    bool isVfr() const;

    bool save(const QString &filename) const;
    /// \return false if the file is missing or not a valid index
    bool load(const QString &filename);

    /**
      Builds the index of the best video stream by reading all packets. Packets without a
      timestamp (raw streams) are handled by decoding. Throws MediaError_sV.
      */
    static FrameIndex_sV scan(const QString &filename) noexcept(false);
};

#endif // MEDIAINFO_SV_H
