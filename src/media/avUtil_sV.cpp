/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "avUtil_sV.h"
#include "mediaError_sV.h"

#include <QObject>
#include <cmath>

MediaError_sV MediaError_sV::fromAv(const QString &operation, const QString &file, int avError)
{
    return MediaError_sV(QObject::tr("%1 failed for %2: %3").arg(operation, file, sVav::errorText(avError)));
}

namespace sVav {

QString errorText(int avError)
{
    char buffer[AV_ERROR_MAX_STRING_SIZE] = {0};
    av_strerror(avError, buffer, sizeof(buffer));
    return QString::fromUtf8(buffer);
}

void quietLog()
{
    static bool done = false;
    if (!done) {
        av_log_set_level(qEnvironmentVariableIsSet("SV_AV_DEBUG") ? AV_LOG_DEBUG : AV_LOG_ERROR);
        done = true;
    }
}

AVPixelFormat swsFormat(int format)
{
    switch (format) {
    case AV_PIX_FMT_YUVJ420P: return AV_PIX_FMT_YUV420P;
    case AV_PIX_FMT_YUVJ422P: return AV_PIX_FMT_YUV422P;
    case AV_PIX_FMT_YUVJ444P: return AV_PIX_FMT_YUV444P;
    case AV_PIX_FMT_YUVJ440P: return AV_PIX_FMT_YUV440P;
    case AV_PIX_FMT_YUVJ411P: return AV_PIX_FMT_YUV411P;
    default: return AVPixelFormat(format);
    }
}

FormatPtr openInput(const QString &filename, int *streamIndex, bool probe)
{
    quietLog();
    AVFormatContext *raw = nullptr;
    int err = avformat_open_input(&raw, filename.toUtf8().constData(), nullptr, nullptr);
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Opening the video"), filename, err);
    }
    FormatPtr format(raw);
    err = probe ? avformat_find_stream_info(format.get(), nullptr) : 0;
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Reading the stream information"), filename, err);
    }
    const int index = av_find_best_stream(format.get(), AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (index < 0) {
        throw MediaError_sV(QObject::tr("%1 has no video stream.").arg(filename));
    }
    if (format->streams[index]->disposition & AV_DISPOSITION_ATTACHED_PIC) {
        throw MediaError_sV(QObject::tr("%1 is an image, not a video.").arg(filename));
    }
    *streamIndex = index;
    return format;
}

CodecPtr openDecoder(const QString &filename, const AVStream *stream, bool frameThreads)
{
    const AVCodec *codec = avcodec_find_decoder(stream->codecpar->codec_id);
    if (codec == nullptr) {
        throw MediaError_sV(QObject::tr("No decoder for the codec %1 of %2.")
                            .arg(avcodec_get_name(stream->codecpar->codec_id), filename));
    }
    CodecPtr context(avcodec_alloc_context3(codec));
    int err = avcodec_parameters_to_context(context.get(), stream->codecpar);
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Setting up the decoder"), filename, err);
    }
    context->pkt_timebase = stream->time_base;
    context->thread_count = 0; // automatic
    context->thread_type = frameThreads ? FF_THREAD_FRAME | FF_THREAD_SLICE : FF_THREAD_SLICE;
    err = avcodec_open2(context.get(), codec, nullptr);
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Opening the decoder"), filename, err);
    }
    return context;
}

int rotation(const AVStream *stream)
{
    const AVPacketSideData *side = av_packet_side_data_get(stream->codecpar->coded_side_data,
                                                           stream->codecpar->nb_coded_side_data,
                                                           AV_PKT_DATA_DISPLAYMATRIX);
    if (side == nullptr || side->size < 9 * 4) {
        return 0;
    }
    // av_display_rotation_get is counter-clockwise
    const double angle = -av_display_rotation_get(reinterpret_cast<const int32_t *>(side->data));
    if (std::isnan(angle)) {
        return 0;
    }
    int degrees = int(std::lround(angle / 90)) * 90 % 360;
    if (degrees < 0) {
        degrees += 360;
    }
    return degrees;
}

void setColorDetails(SwsContext *sws, const AVFrame *frame, bool dstFull)
{
    int colorspace = frame->colorspace;
    if (colorspace == AVCOL_SPC_UNSPECIFIED) {
        // As swscale does by default
        colorspace = SWS_CS_DEFAULT;
    }
    const bool srcFull = frame->color_range == AVCOL_RANGE_JPEG
            || frame->format == AV_PIX_FMT_YUVJ420P || frame->format == AV_PIX_FMT_YUVJ422P
            || frame->format == AV_PIX_FMT_YUVJ444P || frame->format == AV_PIX_FMT_YUVJ440P
            || frame->format == AV_PIX_FMT_YUVJ411P;
    const int *coefficients = sws_getCoefficients(colorspace);
    sws_setColorspaceDetails(sws, coefficients, srcFull ? 1 : 0, sws_getCoefficients(SWS_CS_DEFAULT),
                             dstFull ? 1 : 0, 0, 1 << 16, 1 << 16);
}

}
