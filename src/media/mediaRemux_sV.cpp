/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "mediaRemux_sV.h"
#include "avUtil_sV.h"

#include <QFile>
#include <QObject>
#include <QSet>
#include <QVector>

#include <cstring>

using namespace sVav;

namespace {

bool isMp4Family(const AVOutputFormat *format)
{
    const QString name = QString::fromLatin1(format->name);
    return name.split(',').contains("mp4") || name.split(',').contains("mov");
}

/// True if the MP4/MOV file has movie fragments (a top-level moof box)
bool isFragmented(const QString &file)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) {
        return false;
    }
    while (!f.atEnd()) {
        const QByteArray header = f.read(8);
        if (header.size() < 8) {
            return false;
        }
        quint64 size = (quint64(quint8(header[0])) << 24) | (quint64(quint8(header[1])) << 16)
                | (quint64(quint8(header[2])) << 8) | quint64(quint8(header[3]));
        const QByteArray type = header.mid(4, 4);
        if (type == "moof") {
            return true;
        }
        if (size == 1) {
            const QByteArray large = f.read(8);
            if (large.size() < 8) {
                return false;
            }
            size = 0;
            for (int i = 0; i < 8; i++) {
                size = (size << 8) | quint8(large[i]);
            }
            size -= 8;
        }
        if (size == 0 || size < 8) {
            return false;
        }
        if (!f.seek(f.pos() + qint64(size) - 8)) {
            return false;
        }
    }
    return false;
}

struct Input {
    FormatPtr format;
    int index = -1;
    AVStream *stream = nullptr;
    AVRational frameRate {0, 1};
    int64_t origin = AV_NOPTS_VALUE; ///< Smallest pts, in the stream time base
    bool readError = false;          ///< Reading ended with an error, not at the end of the file
    int corruptPackets = 0;
    bool fragmented = false;         ///< MP4/MOV with movie fragments

    explicit Input(const QString &file)
    {
        format = openInput(file, &index);
        stream = format->streams[index];
        frameRate = stream->avg_frame_rate.num > 0 ? stream->avg_frame_rate : stream->r_frame_rate;
        const QString name = QString::fromLatin1(format->iformat->name);
        fragmented = name.contains("mp4") || name.contains("mov") ? isFragmented(file) : false;
        if (frameRate.num <= 0 || frameRate.den <= 0) {
            throw MediaError_sV(QObject::tr("%1 has no frame rate.").arg(file));
        }
    }

    /// Frame number of a timestamp (relative to the origin)
    int64_t frameOf(int64_t ts) const
    {
        return av_rescale_q_rnd(ts - origin, stream->time_base, av_inv_q(frameRate),
                                AVRounding(AV_ROUND_NEAR_INF | AV_ROUND_PASS_MINMAX));
    }

    /// Reads all packets of the stream (until the end or the first read error)
    QVector<AVPacket *> readAll()
    {
        QVector<AVPacket *> packets;
        while (true) {
            AVPacket *packet = av_packet_alloc();
            const int err = av_read_frame(format.get(), packet);
            if (err < 0) {
                readError = err != AVERROR_EOF;
                av_packet_free(&packet);
                break;
            }
            if (packet->stream_index == index && (packet->flags & AV_PKT_FLAG_CORRUPT)) {
                corruptPackets++;
            }
            if (packet->stream_index != index || (packet->flags & AV_PKT_FLAG_CORRUPT)) {
                av_packet_free(&packet);
                continue;
            }
            if (packet->pts == AV_NOPTS_VALUE) {
                packet->pts = packet->dts;
            }
            if (packet->pts != AV_NOPTS_VALUE && (origin == AV_NOPTS_VALUE || packet->pts < origin)) {
                origin = packet->pts;
            }
            packets << packet;
        }
        if (origin == AV_NOPTS_VALUE) {
            origin = 0;
        }
        return packets;
    }
};

void freeAll(QVector<AVPacket *> &packets)
{
    for (AVPacket *&p : packets) {
        av_packet_free(&p);
    }
    packets.clear();
}

QString difference(const Input &a, const Input &b)
{
    const AVCodecParameters *p = a.stream->codecpar;
    const AVCodecParameters *q = b.stream->codecpar;
    if (p->codec_id != q->codec_id) {
        return QObject::tr("the codec differs (%1, now %2)").arg(avcodec_get_name(p->codec_id), avcodec_get_name(q->codec_id));
    }
    if (p->width != q->width || p->height != q->height) {
        return QObject::tr("the frame size differs (%1×%2, now %3×%4)").arg(p->width).arg(p->height).arg(q->width).arg(q->height);
    }
    if (p->format != q->format) {
        return QObject::tr("the pixel format differs");
    }
    if (av_cmp_q(a.frameRate, b.frameRate) != 0) {
        return QObject::tr("the frame rate differs");
    }
    if (p->extradata_size != q->extradata_size
            || (p->extradata_size > 0 && std::memcmp(p->extradata, q->extradata, size_t(p->extradata_size)) != 0)) {
        return QObject::tr("the encoder parameters differ (e.g. another encoder version or options)");
    }
    return QString();
}
}

bool MediaRemux_sV::canJoin(const QString &first, const QString &second, QString *why) noexcept(false)
{
    const Input a(first);
    const Input b(second);
    const QString diff = difference(a, b);
    if (!diff.isEmpty() && why != nullptr) {
        *why = QObject::tr("The earlier part of %1 cannot be joined with new frames: %2.").arg(first, diff);
    }
    return diff.isEmpty();
}

int64_t MediaRemux_sV::packetCount(const QString &file) noexcept(false)
{
    Input in(file);
    QVector<AVPacket *> packets = in.readAll();
    const int64_t count = packets.size();
    freeAll(packets);
    return count;
}

int64_t MediaRemux_sV::completeFrames(const QString &file) noexcept(false)
{
    Input in(file);
    QVector<AVPacket *> packets = in.readAll();
    CodecPtr decoder = openDecoder(file, in.stream);
    FramePtr frame(av_frame_alloc());

    QSet<int64_t> decoded;
    QVector<int64_t> keyframes; // in read order
    bool damaged = in.readError || in.corruptPackets > 0;
    auto receive = [&]() {
        while (avcodec_receive_frame(decoder.get(), frame.get()) == 0) {
            if (!(frame->flags & AV_FRAME_FLAG_CORRUPT) && frame->decode_error_flags == 0) {
                const int64_t ts = frame->best_effort_timestamp != AV_NOPTS_VALUE ? frame->best_effort_timestamp : frame->pts;
                decoded.insert(in.frameOf(ts));
            } else {
                damaged = true;
            }
            av_frame_unref(frame.get());
        }
    };
    for (AVPacket *packet : packets) {
        if (packet->flags & AV_PKT_FLAG_KEY) {
            keyframes << in.frameOf(packet->pts);
        }
        if (avcodec_send_packet(decoder.get(), packet) < 0) {
            damaged = true;
            break; // keep what decoded so far
        }
        receive();
    }
    avcodec_send_packet(decoder.get(), nullptr);
    receive();
    const int64_t packetCount = packets.size();
    freeAll(packets);

    int64_t prefix = 0; // frames 0 … prefix−1 decoded
    while (decoded.contains(prefix)) {
        prefix++;
    }
    if (in.stream->codecpar->video_delay == 0 && decoder->has_b_frames == 0) {
        // No reordering: every frame decoded in order is complete, and the next part can follow any
        // of them (ProRes, FFV1)
        return prefix;
    }
    // Frames are reordered (B-frames): keep whole groups of pictures, so that no kept frame refers
    // to one that is dropped
    keyframes << packetCount; // the end of the last group, if it is complete
    int64_t complete = 0;
    for (int i = 0; i < keyframes.size(); i++) {
        int64_t end = keyframes.at(i);
        if (i == keyframes.size() - 1) {
            // The last group: complete if the file ends cleanly after a fragment (fragmented MP4/MOV
            // write one group per fragment) and all of it decoded
            if (damaged || !in.fragmented) {
                break;
            }
            end = prefix;
        }
        if (end <= complete) {
            continue;
        }
        if (prefix < end) {
            break;
        }
        complete = end;
    }
    return complete;
}

void MediaRemux_sV::join(const QString &first, int64_t frames, const QString &second, const QString &output) noexcept(false)
{
    Input a(first);
    QVector<AVPacket *> packetsA = a.readAll();
    std::unique_ptr<Input> b;
    QVector<AVPacket *> packetsB;
    struct Cleanup {
        QVector<AVPacket *> &a, &b;
        ~Cleanup() { freeAll(a); freeAll(b); }
    } cleanup { packetsA, packetsB };

    if (!second.isEmpty()) {
        b.reset(new Input(second));
        const QString diff = difference(a, *b);
        if (!diff.isEmpty()) {
            throw MediaError_sV(QObject::tr("%1 and %2 cannot be joined: %3.").arg(first, second, diff));
        }
        packetsB = b->readAll();
    }

    AVFormatContext *raw = nullptr;
    int err = avformat_alloc_output_context2(&raw, nullptr, nullptr, output.toUtf8().constData());
    if (err < 0 || raw == nullptr) {
        // e.g. output.mp4.joining: use the format of the input
        err = avformat_alloc_output_context2(&raw, nullptr, a.format->iformat->name, output.toUtf8().constData());
    }
    if (err < 0 || raw == nullptr) {
        throw MediaError_sV::fromAv(QObject::tr("Creating the video"), output, err);
    }
    struct OutputFreer {
        void operator()(AVFormatContext *c) const
        {
            if (c->pb != nullptr && !(c->oformat->flags & AVFMT_NOFILE)) {
                avio_closep(&c->pb);
            }
            avformat_free_context(c);
        }
    };
    std::unique_ptr<AVFormatContext, OutputFreer> out(raw);
    AVStream *stream = avformat_new_stream(out.get(), nullptr);
    if (stream == nullptr) {
        throw MediaError_sV::fromAv(QObject::tr("Creating the video stream"), output, AVERROR(ENOMEM));
    }
    err = avcodec_parameters_copy(stream->codecpar, a.stream->codecpar);
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Creating the video stream"), output, err);
    }
    if (avformat_query_codec(out->oformat, stream->codecpar->codec_id, FF_COMPLIANCE_NORMAL) != 1) {
        stream->codecpar->codec_tag = 0;
    } else if (stream->codecpar->codec_tag != 0
               && av_codec_get_id(out->oformat->codec_tag, stream->codecpar->codec_tag) != stream->codecpar->codec_id) {
        stream->codecpar->codec_tag = 0;
    }
    stream->time_base = a.stream->time_base;
    stream->avg_frame_rate = a.frameRate;
    stream->r_frame_rate = a.frameRate;
    if (!(out->oformat->flags & AVFMT_NOFILE)) {
        err = avio_open(&out->pb, output.toUtf8().constData(), AVIO_FLAG_WRITE);
        if (err < 0) {
            throw MediaError_sV::fromAv(QObject::tr("Opening the output file"), output, err);
        }
    }
    AVDictionary *options = nullptr;
    if (isMp4Family(out->oformat)) {
        av_dict_set(&options, "movflags", "+faststart", 0);
    }
    err = avformat_write_header(out.get(), &options);
    av_dict_free(&options);
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Writing the video header"), output, err);
    }

    // Timestamps in frame units relative to the origin of each part, then in the output time base
    const AVRational frameTb = av_inv_q(a.frameRate);
    auto write = [&](const Input &in, AVPacket *packet, int64_t offsetFrames) {
        const int64_t offset = av_rescale_q(offsetFrames, frameTb, in.stream->time_base);
        if (packet->pts != AV_NOPTS_VALUE) {
            packet->pts = packet->pts - in.origin + offset;
        }
        if (packet->dts != AV_NOPTS_VALUE) {
            packet->dts = packet->dts - in.origin + offset;
        }
        av_packet_rescale_ts(packet, in.stream->time_base, stream->time_base);
        packet->stream_index = stream->index;
        packet->pos = -1;
        const int e = av_interleaved_write_frame(out.get(), packet);
        if (e < 0) {
            throw MediaError_sV::fromAv(QObject::tr("Writing the video"), output, e);
        }
    };
    int64_t written = 0;
    for (AVPacket *packet : packetsA) {
        if (frames >= 0 && a.frameOf(packet->pts) >= frames) {
            continue;
        }
        write(a, packet, 0);
        written++;
    }
    if (frames >= 0 && written < frames) {
        throw MediaError_sV(QObject::tr("%1 has only %2 of the %3 frames to keep.").arg(first).arg(written).arg(frames));
    }
    const int64_t offset = frames >= 0 ? frames : written;
    for (AVPacket *packet : packetsB) {
        write(*b, packet, offset);
    }
    err = av_write_trailer(out.get());
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Writing the end of the video"), output, err);
    }
    if (!(out->oformat->flags & AVFMT_NOFILE)) {
        err = avio_closep(&out->pb);
        if (err < 0) {
            throw MediaError_sV::fromAv(QObject::tr("Closing the video"), output, err);
        }
    }
}
