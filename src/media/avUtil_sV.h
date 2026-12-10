/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef AVUTIL_SV_H
#define AVUTIL_SV_H

// Internal helpers of the media library; not included by code outside src/media.

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/display.h>
#include <libavutil/imgutils.h>
#include <libavutil/pixdesc.h>
#include <libswscale/swscale.h>
}

#include <memory>
#include <QString>

namespace sVav {

struct FormatCloser { void operator()(AVFormatContext *c) const { avformat_close_input(&c); } };
struct CodecFreer { void operator()(AVCodecContext *c) const { avcodec_free_context(&c); } };
struct FrameFreer { void operator()(AVFrame *f) const { av_frame_free(&f); } };
struct PacketFreer { void operator()(AVPacket *p) const { av_packet_free(&p); } };
struct SwsFreer { void operator()(SwsContext *s) const { sws_freeContext(s); } };

using FormatPtr = std::unique_ptr<AVFormatContext, FormatCloser>;
using CodecPtr = std::unique_ptr<AVCodecContext, CodecFreer>;
using FramePtr = std::unique_ptr<AVFrame, FrameFreer>;
using PacketPtr = std::unique_ptr<AVPacket, PacketFreer>;
using SwsPtr = std::unique_ptr<SwsContext, SwsFreer>;

QString errorText(int avError);

/// Opens the file and finds the best video stream. Throws MediaError_sV.
/**
  \param probe Read the first packets to find the stream parameters (avformat_find_stream_info).
         Only files whose header describes the stream completely, such as the proxies, can skip it.
  */
FormatPtr openInput(const QString &filename, int *streamIndex, bool probe = true);
/// Opens a decoder for the stream (multi-threaded). Throws MediaError_sV.
/// \param frameThreads Frame threading: faster in sequence, but a seek decodes one frame per thread
CodecPtr openDecoder(const QString &filename, const AVStream *stream, bool frameThreads = true);

/// Rotation (0, 90, 180, 270, clockwise) of the stream's display matrix
int rotation(const AVStream *stream);

/**
  Pixel format for swscale: the deprecated full-range formats (yuvj420p, …) become their
  yuv counterparts; the range is set with setColorDetails().
  */
AVPixelFormat swsFormat(int format);
/// Sets the YUV→RGB coefficients and ranges of the source frame on a swscale context
void setColorDetails(SwsContext *sws, const AVFrame *frame, bool dstFull = true);
/// Logs only libav errors (once per process)
void quietLog();

}

#endif // AVUTIL_SV_H
