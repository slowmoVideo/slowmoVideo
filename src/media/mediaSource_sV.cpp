/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "mediaSource_sV.h"
#include "mediaError_sV.h"
#include "avUtil_sV.h"

#include <QObject>
#include <opencv2/imgproc.hpp>

using namespace sVav;

struct MediaSource_sV::Private
{
    FormatPtr format;
    CodecPtr decoder;
    AVStream *stream = nullptr;
    int streamIndex = -1;
    PacketPtr packet;
    FramePtr frame;
    SwsPtr sws16;
    SwsPtr sws8;
    /// Index of the frame in \c frame, -1 if none
    int64_t current = -1;
    /// The decoder has been drained (end of file)
    bool eof = false;
    bool hasFrame = false;
};

MediaSource_sV::MediaSource_sV(const QString &filename, std::shared_ptr<const FrameIndex_sV> index,
                               bool lowLatency) noexcept(false) :
    d(new Private),
    m_index(std::move(index)),
    m_filename(filename)
{
    d->format = openInput(filename, &d->streamIndex, !lowLatency);
    d->stream = d->format->streams[d->streamIndex];
    for (unsigned i = 0; i < d->format->nb_streams; i++) {
        if (int(i) != d->streamIndex) {
            d->format->streams[i]->discard = AVDISCARD_ALL;
        }
    }
    d->decoder = openDecoder(filename, d->stream, !lowLatency);
    d->packet.reset(av_packet_alloc());
    d->frame.reset(av_frame_alloc());
    m_rotation = sVav::rotation(d->stream);
    if (m_index == nullptr || m_index->size() == 0) {
        throw MediaError_sV(QObject::tr("%1: no frame index.").arg(filename));
    }
}

MediaSource_sV::~MediaSource_sV() = default;

int64_t MediaSource_sV::frameCount() const
{
    return m_index->size();
}

const AVFrame *MediaSource_sV::decode(int64_t index) noexcept(false)
{
    if (index < 0 || index >= m_index->size()) {
        throw MediaError_sV(QObject::tr("Frame %1 does not exist; %2 has %3 frames.")
                            .arg(index).arg(m_filename).arg(m_index->size()));
    }
    if (index == d->current && d->hasFrame) {
        return d->frame.get();
    }
    const int64_t target = m_index->pts[index];

    // Decode forward if no keyframe lies between the current frame and the target
    const int64_t keyframe = m_index->keyframeBefore(index);
    // (or the target is the keyframe right after the current frame)
    const bool forward = d->hasFrame && !d->eof && index > d->current && keyframe <= d->current + 1;
    if (!forward) {
        const int err = av_seek_frame(d->format.get(), d->streamIndex, m_index->pts[keyframe], AVSEEK_FLAG_BACKWARD);
        if (err < 0) {
            throw MediaError_sV::fromAv(QObject::tr("Seeking to frame %1").arg(index), m_filename, err);
        }
        avcodec_flush_buffers(d->decoder.get());
        d->eof = false;
        d->hasFrame = false;
        d->current = -1;
        m_seeks++;
    }

    bool sentFlush = false;
    while (true) {
        int err = avcodec_receive_frame(d->decoder.get(), d->frame.get());
        if (err == 0) {
            int64_t ts = d->frame->best_effort_timestamp;
            if (ts == AV_NOPTS_VALUE) {
                ts = d->frame->pts;
            }
            d->hasFrame = true;
            d->current = m_index->lowerBound(ts);
            if (ts >= target) {
                // ts > target: the frame of the index is missing in the stream; use the next one
                return d->frame.get();
            }
            continue;
        }
        if (err == AVERROR_EOF) {
            d->eof = true;
            d->hasFrame = false;
            throw MediaError_sV(QObject::tr("Frame %1 of %2 could not be decoded (end of the stream).")
                                .arg(index).arg(m_filename));
        }
        if (err != AVERROR(EAGAIN)) {
            throw MediaError_sV::fromAv(QObject::tr("Decoding frame %1").arg(index), m_filename, err);
        }

        // The decoder needs more data
        if (sentFlush) {
            continue;
        }
        err = av_read_frame(d->format.get(), d->packet.get());
        if (err < 0) {
            if (err != AVERROR_EOF) {
                qWarning() << "Reading" << m_filename << "stopped:" << errorText(err);
            }
            avcodec_send_packet(d->decoder.get(), nullptr);
            sentFlush = true;
            continue;
        }
        if (d->packet->stream_index == d->streamIndex) {
            err = avcodec_send_packet(d->decoder.get(), d->packet.get());
            if (err < 0 && err != AVERROR(EAGAIN) && err != AVERROR_INVALIDDATA) {
                av_packet_unref(d->packet.get());
                throw MediaError_sV::fromAv(QObject::tr("Decoding frame %1").arg(index), m_filename, err);
            }
        }
        av_packet_unref(d->packet.get());
    }
}

namespace {
cv::Mat rotate(const cv::Mat &mat, int rotation)
{
    cv::Mat out;
    switch (rotation) {
    case 90: cv::rotate(mat, out, cv::ROTATE_90_CLOCKWISE); return out;
    case 180: cv::rotate(mat, out, cv::ROTATE_180); return out;
    case 270: cv::rotate(mat, out, cv::ROTATE_90_COUNTERCLOCKWISE); return out;
    default: return mat;
    }
}
}

cv::Mat MediaSource_sV::frame(int64_t index) noexcept(false)
{
    const AVFrame *f = decode(index);
    d->sws16.reset(sws_getCachedContext(d->sws16.release(), f->width, f->height, swsFormat(f->format),
                                        f->width, f->height, AV_PIX_FMT_BGR48LE,
                                        SWS_BICUBIC, nullptr, nullptr, nullptr));
    if (!d->sws16) {
        throw MediaError_sV(QObject::tr("Cannot convert the pixel format %1 of %2.")
                            .arg(av_get_pix_fmt_name(AVPixelFormat(f->format))).arg(m_filename));
    }
    setColorDetails(d->sws16.get(), f);
    cv::Mat mat(f->height, f->width, CV_16UC3);
    uint8_t *dst[4] = {mat.data, nullptr, nullptr, nullptr};
    int dstStride[4] = {int(mat.step[0]), 0, 0, 0};
    sws_scale(d->sws16.get(), f->data, f->linesize, 0, f->height, dst, dstStride);
    return rotate(mat, m_rotation);
}

QImage MediaSource_sV::image(int64_t index) noexcept(false)
{
    const AVFrame *f = decode(index);
    d->sws8.reset(sws_getCachedContext(d->sws8.release(), f->width, f->height, swsFormat(f->format),
                                       f->width, f->height, AV_PIX_FMT_RGB32,
                                       SWS_BICUBIC, nullptr, nullptr, nullptr));
    if (!d->sws8) {
        throw MediaError_sV(QObject::tr("Cannot convert the pixel format %1 of %2.")
                            .arg(av_get_pix_fmt_name(AVPixelFormat(f->format))).arg(m_filename));
    }
    setColorDetails(d->sws8.get(), f);
    QImage image(f->width, f->height, QImage::Format_RGB32);
    uint8_t *dst[4] = {image.bits(), nullptr, nullptr, nullptr};
    int dstStride[4] = {int(image.bytesPerLine()), 0, 0, 0};
    sws_scale(d->sws8.get(), f->data, f->linesize, 0, f->height, dst, dstStride);
    if (m_rotation != 0) {
        image = image.transformed(QTransform().rotate(m_rotation));
    }
    return image;
}

QImage toQImage(const cv::Mat &bgr16)
{
    CV_Assert(bgr16.type() == CV_16UC3);
    cv::Mat bgr8;
    bgr16.convertTo(bgr8, CV_8U, 1.0 / 257);
    QImage image(bgr8.cols, bgr8.rows, QImage::Format_RGB32);
    cv::Mat bgra(bgr8.rows, bgr8.cols, CV_8UC4, image.bits(), image.bytesPerLine());
    cv::cvtColor(bgr8, bgra, cv::COLOR_BGR2BGRA);
    return image;
}

cv::Mat toMat16(const QImage &image)
{
    const QImage rgb32 = image.convertToFormat(QImage::Format_RGB32);
    const cv::Mat bgra(rgb32.height(), rgb32.width(), CV_8UC4, const_cast<uchar *>(rgb32.constBits()),
                       rgb32.bytesPerLine());
    cv::Mat bgr8, bgr16;
    cv::cvtColor(bgra, bgr8, cv::COLOR_BGRA2BGR);
    bgr8.convertTo(bgr16, CV_16U, 257);
    return bgr16;
}
