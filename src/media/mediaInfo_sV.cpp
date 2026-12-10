/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "mediaInfo_sV.h"
#include "mediaError_sV.h"
#include "avUtil_sV.h"

#include <QFile>
#include <QDataStream>
#include <QObject>
#include <QSaveFile>
#include <algorithm>

using namespace sVav;

MediaInfo_sV MediaInfo_sV::probe(const QString &filename) noexcept(false)
{
    int streamIndex = -1;
    FormatPtr format = openInput(filename, &streamIndex);
    const AVStream *stream = format->streams[streamIndex];
    const AVCodecParameters *par = stream->codecpar;

    MediaInfo_sV info;
    info.filename = filename;
    info.codec = QString::fromLatin1(avcodec_get_name(par->codec_id));
    info.width = par->width;
    info.height = par->height;
    const AVPixFmtDescriptor *desc = av_pix_fmt_desc_get(AVPixelFormat(par->format));
    if (desc != nullptr) {
        info.pixelFormat = QString::fromLatin1(desc->name);
        info.bitDepth = desc->comp[0].depth;
    }
    info.colorRange = QString::fromLatin1(av_color_range_name(par->color_range));
    info.colorSpace = QString::fromLatin1(av_color_space_name(par->color_space));

    AVRational rate = stream->avg_frame_rate;
    if (rate.num <= 0 || rate.den <= 0) {
        rate = stream->r_frame_rate;
    }
    if (rate.num <= 0 || rate.den <= 0) {
        rate = av_guess_frame_rate(format.get(), const_cast<AVStream *>(stream), nullptr);
    }
    if (rate.num <= 0 || rate.den <= 0) {
        throw MediaError_sV(QObject::tr("The frame rate of %1 is unknown.").arg(filename));
    }
    av_reduce(&rate.num, &rate.den, rate.num, rate.den, INT32_MAX);
    info.rateNum = rate.num;
    info.rateDen = rate.den;
    info.realRateNum = stream->r_frame_rate.num;
    info.realRateDen = stream->r_frame_rate.den > 0 ? stream->r_frame_rate.den : 1;

    if (stream->duration != AV_NOPTS_VALUE) {
        info.duration = stream->duration * av_q2d(stream->time_base);
    } else if (format->duration != AV_NOPTS_VALUE) {
        info.duration = format->duration / double(AV_TIME_BASE);
    }
    info.frameCount = stream->nb_frames > 0 ? stream->nb_frames
                                            : int64_t(info.duration * av_q2d(rate) + 0.5);
    info.rotation = sVav::rotation(stream);
    return info;
}


int64_t FrameIndex_sV::lowerBound(int64_t timestamp) const
{
    return std::lower_bound(pts.begin(), pts.end(), timestamp) - pts.begin();
}

int64_t FrameIndex_sV::keyframeBefore(int64_t index) const
{
    for (int64_t i = std::min(index, size() - 1); i > 0; i--) {
        if (keyframe[i]) {
            return i;
        }
    }
    return 0;
}

bool FrameIndex_sV::isVfr() const
{
    if (pts.size() < 3) {
        return false;
    }
    std::vector<int64_t> deltas;
    deltas.reserve(pts.size() - 1);
    for (size_t i = 1; i < pts.size(); i++) {
        deltas.push_back(pts[i] - pts[i - 1]);
    }
    std::vector<int64_t> sorted = deltas;
    std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
    const double median = double(sorted[sorted.size() / 2]);
    for (int64_t d : deltas) {
        if (std::abs(d - median) > 0.1 * median) {
            return true;
        }
    }
    return false;
}

namespace {
const quint32 IndexMagic = 0x73564658; // "sVFX"
const quint32 IndexVersion = 1;
}

bool FrameIndex_sV::save(const QString &filename) const
{
    QSaveFile file(filename);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    QDataStream out(&file);
    out.setVersion(QDataStream::Qt_6_5);
    out << IndexMagic << IndexVersion << qint32(timeBaseNum) << qint32(timeBaseDen) << qint64(pts.size());
    for (size_t i = 0; i < pts.size(); i++) {
        out << qint64(pts[i]) << quint8(keyframe[i]);
    }
    return out.status() == QDataStream::Ok && file.commit();
}

bool FrameIndex_sV::load(const QString &filename)
{
    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    QDataStream in(&file);
    in.setVersion(QDataStream::Qt_6_5);
    quint32 magic = 0, version = 0;
    qint32 num = 0, den = 0;
    qint64 count = 0;
    in >> magic >> version >> num >> den >> count;
    if (magic != IndexMagic || version != IndexVersion || den <= 0 || count < 0
            || count * 9 > file.size()) {
        return false;
    }
    FrameIndex_sV index;
    index.timeBaseNum = num;
    index.timeBaseDen = den;
    index.pts.resize(count);
    index.keyframe.resize(count);
    for (qint64 i = 0; i < count; i++) {
        qint64 p;
        quint8 k;
        in >> p >> k;
        index.pts[i] = p;
        index.keyframe[i] = k;
    }
    if (in.status() != QDataStream::Ok || !std::is_sorted(index.pts.begin(), index.pts.end())) {
        return false;
    }
    *this = std::move(index);
    return true;
}

namespace {
/// Index from decoding every frame (for streams whose packets have no timestamps)
FrameIndex_sV scanByDecoding(const QString &filename)
{
    int streamIndex = -1;
    FormatPtr format = openInput(filename, &streamIndex);
    AVStream *stream = format->streams[streamIndex];
    CodecPtr decoder = openDecoder(filename, stream);
    PacketPtr packet(av_packet_alloc());
    FramePtr frame(av_frame_alloc());

    std::vector<std::pair<int64_t, uint8_t>> frames;
    int64_t counter = 0;
    auto receive = [&]() {
        while (avcodec_receive_frame(decoder.get(), frame.get()) == 0) {
            int64_t ts = frame->best_effort_timestamp;
            if (ts == AV_NOPTS_VALUE) {
                ts = counter;
            }
            counter++;
            frames.emplace_back(ts, (frame->flags & AV_FRAME_FLAG_KEY) ? 1 : 0);
            av_frame_unref(frame.get());
        }
    };
    while (av_read_frame(format.get(), packet.get()) >= 0) {
        if (packet->stream_index == streamIndex) {
            avcodec_send_packet(decoder.get(), packet.get());
            receive();
        }
        av_packet_unref(packet.get());
    }
    avcodec_send_packet(decoder.get(), nullptr);
    receive();

    std::sort(frames.begin(), frames.end());
    FrameIndex_sV index;
    index.timeBaseNum = stream->time_base.num;
    index.timeBaseDen = stream->time_base.den;
    for (const auto &f : frames) {
        if (!index.pts.empty() && index.pts.back() == f.first) {
            continue;
        }
        index.pts.push_back(f.first);
        index.keyframe.push_back(f.second);
    }
    if (!index.keyframe.empty()) {
        index.keyframe[0] = 1;
    }
    return index;
}
}

FrameIndex_sV FrameIndex_sV::scan(const QString &filename) noexcept(false)
{
    int streamIndex = -1;
    FormatPtr format = openInput(filename, &streamIndex);
    AVStream *stream = format->streams[streamIndex];
    // Only the video stream is read
    for (unsigned i = 0; i < format->nb_streams; i++) {
        if (int(i) != streamIndex) {
            format->streams[i]->discard = AVDISCARD_ALL;
        }
    }

    PacketPtr packet(av_packet_alloc());
    std::vector<std::pair<int64_t, uint8_t>> packets;
    bool missingPts = false;
    int err;
    while ((err = av_read_frame(format.get(), packet.get())) >= 0) {
        if (packet->stream_index == streamIndex && !(packet->flags & AV_PKT_FLAG_DISCARD)) {
            if (packet->pts == AV_NOPTS_VALUE) {
                missingPts = true;
                av_packet_unref(packet.get());
                break;
            }
            packets.emplace_back(packet->pts, (packet->flags & AV_PKT_FLAG_KEY) ? 1 : 0);
        }
        av_packet_unref(packet.get());
    }
    if (err < 0 && err != AVERROR_EOF) {
        qWarning() << "Reading" << filename << "stopped:" << errorText(err);
    }
    if (missingPts) {
        return scanByDecoding(filename);
    }

    std::sort(packets.begin(), packets.end());
    FrameIndex_sV index;
    index.timeBaseNum = stream->time_base.num;
    index.timeBaseDen = stream->time_base.den;
    index.pts.reserve(packets.size());
    index.keyframe.reserve(packets.size());
    for (const auto &p : packets) {
        if (!index.pts.empty() && index.pts.back() == p.first) {
            continue; // duplicate timestamp
        }
        index.pts.push_back(p.first);
        index.keyframe.push_back(p.second);
    }
    if (index.pts.empty()) {
        throw MediaError_sV(QObject::tr("%1 contains no video frames.").arg(filename));
    }
    index.keyframe[0] = 1;
    return index;
}
