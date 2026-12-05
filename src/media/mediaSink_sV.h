/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef MEDIASINK_SV_H
#define MEDIASINK_SV_H

#include "mediaError_sV.h"

#include <QImage>
#include <opencv2/core.hpp>
#include <QList>
#include <QPair>
#include <QSize>
#include <QString>
#include <QStringList>

#include <memory>

/**
  Encodes frames to a video file with libavcodec (spec 004, R4).

  The codec comes from a preset; expert options ("key=value:key=value", as AVDictionary) are
  applied on top of the preset's options. The container follows the file extension.
  Errors throw MediaError_sV naming the file and the libav error.
  */
class MediaSink_sV
{
public:
    enum Preset { H264, HEVC, HEVC10, ProRes, FFV1 };

    /// Encoder, pixel format and options of a preset
    struct EncoderSettings {
        QString encoder;
        QString pixelFormat;
        QList<QPair<QString, QString> > options;
    };

    static QList<Preset> presets();
    /// Identifier stored in project files and used by `render --codec`: h264, hevc, prores, ffv1
    static QString presetId(Preset preset);
    /// Name for the user interface
    static QString presetName(Preset preset);
    /**
      Preset for an identifier. Also accepts the encoder names older projects stored
      (libx264, libx265, prores_ks, …); an empty identifier is H.264.
      \param ok is set to false for unknown identifiers (the result is then H.264).
      */
    static Preset presetFromId(const QString &id, bool *ok = nullptr);
    /// File extension without dot that fits the preset: mp4, mov, mkv
    static QString defaultExtension(Preset preset);
    static EncoderSettings settings(Preset preset);
    /// True if the container chosen by the file extension can hold the preset's codec
    static bool fitsContainer(Preset preset, const QString &filename);

    /**
      Parses expert options "key=value:key=value". Values containing : or = are quoted with
      single quotes or escaped with a backslash. Throws MediaError_sV for invalid syntax.
      */
    static QList<QPair<QString, QString> > parseOptions(const QString &options);

    /**
      Opens the file and the encoder. Throws MediaError_sV.
      \param rateNum, rateDen exact frame rate, e.g. 30000/1001
      Sizes that the pixel format cannot hold (odd sizes for 4:2:0) are rounded down to even.
      \param resumable for renders (spec 003 B15): MP4 and MOV are written in fragments, so a file
        cut off by a crash plays up to the last fragment, and H.264/HEVC use closed groups of pictures
        of 2 s (one fragment each), so that the frames kept on resuming end at a keyframe. Finish the
        file with MediaRemux_sV::remux() to get a regular file with the index at the start.
      */
    MediaSink_sV(const QString &filename, QSize size, int rateNum, int rateDen, Preset preset,
                 const QString &options = QString(), bool resumable = false) noexcept(false);
    /// Finishes the file if finish() was not called, so that the frames written so far play.
    ~MediaSink_sV();

    /// Frame size in the file
    QSize size() const;
    /// Name of the libav encoder, e.g. libx264
    QString encoderName() const;

    /// Encodes the next frame; it is scaled if its size differs. Throws MediaError_sV.
    void write(const QImage &image) noexcept(false);
    /**
      Encodes the next frame from 16-bit BGR (\c CV_16UC3). Encoders with more than 8 bit per
      component (ProRes, HEVC 10 bit) get the 16-bit values; 8-bit encoders get the frame
      rounded to 8 bit first, as write(QImage) (spec 006, 6c).
      */
    void write(const cv::Mat &bgr16) noexcept(false);
    /// Bits per component of the encoder's pixel format
    int bitDepth() const;
    /// Flushes the encoder and writes the end of the file. Throws MediaError_sV.
    void finish() noexcept(false);
    int64_t framesWritten() const;

private:
    struct Private;
    std::unique_ptr<Private> d;
};

#endif // MEDIASINK_SV_H
