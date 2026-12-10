/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "mediaSink_sV.h"
#include "avUtil_sV.h"
#include "mediaSource_sV.h"

extern "C" {
#include <libavutil/dict.h>
#include <libavutil/opt.h>
}

#include <QCoreApplication>
#include <cmath>
#include <QDebug>
#include <QFileInfo>
#include <QObject>

using namespace sVav;

namespace {

struct OutputFreer {
    void operator()(AVFormatContext *c) const
    {
        if (c->pb != nullptr && !(c->oformat->flags & AVFMT_NOFILE)) {
            avio_closep(&c->pb);
        }
        avformat_free_context(c);
    }
};
using OutputPtr = std::unique_ptr<AVFormatContext, OutputFreer>;

/// Owns an AVDictionary; get() gives the pointer for functions that change it.
class Dict
{
public:
    ~Dict() { av_dict_free(&m_dict); }
    AVDictionary **get() { return &m_dict; }
    AVDictionary *dict() const { return m_dict; }
private:
    AVDictionary *m_dict = nullptr;
};

bool isMp4Family(const AVOutputFormat *format)
{
    const QString name = QString::fromLatin1(format->name);
    return name.split(',').contains("mp4") || name.split(',').contains("mov");
}

}

struct MediaSink_sV::Private
{
    QString filename;
    OutputPtr output;
    CodecPtr encoder;
    AVStream *stream = nullptr;
    FramePtr frame;
    PacketPtr packet;
    SwsPtr sws;
    QSize size;
    int64_t written = 0;
    bool finished = false;

    void writePackets()
    {
        while (true) {
            int err = avcodec_receive_packet(encoder.get(), packet.get());
            if (err == AVERROR(EAGAIN) || err == AVERROR_EOF) {
                return;
            }
            if (err < 0) {
                throw MediaError_sV::fromAv(QObject::tr("Encoding the video"), filename, err);
            }
            av_packet_rescale_ts(packet.get(), encoder->time_base, stream->time_base);
            packet->stream_index = stream->index;
            err = av_interleaved_write_frame(output.get(), packet.get());
            if (err < 0) {
                throw MediaError_sV::fromAv(QObject::tr("Writing the video"), filename, err);
            }
        }
    }
};

QList<MediaSink_sV::Preset> MediaSink_sV::presets()
{
    return QList<Preset>() << H264 << HEVC << HEVC10 << ProRes << FFV1;
}

QString MediaSink_sV::presetId(Preset preset)
{
    switch (preset) {
    case H264: return "h264";
    case HEVC: return "hevc";
    case HEVC10: return "hevc10";
    case ProRes: return "prores";
    case FFV1: return "ffv1";
    }
    return "h264";
}

QString MediaSink_sV::presetName(Preset preset)
{
    switch (preset) {
    case H264: return QCoreApplication::translate("MediaSink_sV", "H.264 (plays everywhere)");
    case HEVC: return QCoreApplication::translate("MediaSink_sV", "HEVC/H.265 (smaller files)");
    case HEVC10: return QCoreApplication::translate("MediaSink_sV", "HEVC/H.265 10 bit (smaller files, no banding)");
    case ProRes: return QCoreApplication::translate("MediaSink_sV", "ProRes 422 HQ (for editing, 10 bit)");
    case FFV1: return QCoreApplication::translate("MediaSink_sV", "FFV1 (lossless)");
    }
    return QString();
}

MediaSink_sV::Preset MediaSink_sV::presetFromId(const QString &id, bool *ok)
{
    const QString key = id.trimmed().toLower();
    if (ok != nullptr) {
        *ok = true;
    }
    if (key.isEmpty() || key == "h264" || key == "libx264" || key == "x264" || key == "avc") {
        return H264;
    }
    if (key == "hevc" || key == "h265" || key == "libx265" || key == "x265") {
        return HEVC;
    }
    if (key == "hevc10" || key == "h265-10" || key == "x265-10") {
        return HEVC10;
    }
    if (key == "prores" || key == "prores_ks" || key == "prores_aw") {
        return ProRes;
    }
    if (key == "ffv1") {
        return FFV1;
    }
    if (ok != nullptr) {
        *ok = false;
    }
    return H264;
}

QString MediaSink_sV::defaultExtension(Preset preset)
{
    switch (preset) {
    case H264:
    case HEVC:
    case HEVC10:
        return "mp4";
    case ProRes:
        return "mov";
    case FFV1:
        return "mkv";
    }
    return "mp4";
}

MediaSink_sV::EncoderSettings MediaSink_sV::settings(Preset preset)
{
    EncoderSettings s;
    switch (preset) {
    case H264:
        s.encoder = "libx264";
        s.pixelFormat = "yuv420p";
        // x264 picks 1.5 threads per core, each holding frames (about 1 GB at 1080p on 16 cores). The
        // render delivers a few frames per second, which 8 threads encode easily (spec 005, 5b).
        s.options << qMakePair(QString("crf"), QString("18")) << qMakePair(QString("preset"), QString("medium"))
                  << qMakePair(QString("threads"), QString("8"));
        break;
    case HEVC:
    case HEVC10:
        s.encoder = "libx265";
        s.pixelFormat = preset == HEVC10 ? "yuv420p10le" : "yuv420p";
        s.options << qMakePair(QString("crf"), QString("20")) << qMakePair(QString("preset"), QString("medium"))
                  << qMakePair(QString("x265-params"), QString("log-level=error"));
        break;
    case ProRes:
        s.encoder = "prores_ks";
        s.pixelFormat = "yuv422p10le";
        s.options << qMakePair(QString("profile"), QString("hq")) << qMakePair(QString("vendor"), QString("apl0"));
        break;
    case FFV1:
        s.encoder = "ffv1";
        s.pixelFormat = "bgr0";
        s.options << qMakePair(QString("level"), QString("3")) << qMakePair(QString("slicecrc"), QString("1"));
        break;
    }
    return s;
}

bool MediaSink_sV::fitsContainer(Preset preset, const QString &filename)
{
    const AVOutputFormat *format = av_guess_format(nullptr, filename.toUtf8().constData(), nullptr);
    const AVCodec *codec = avcodec_find_encoder_by_name(settings(preset).encoder.toLatin1().constData());
    if (format == nullptr || codec == nullptr) {
        return false;
    }
    return avformat_query_codec(format, codec->id, FF_COMPLIANCE_NORMAL) != 0;
}

QList<QPair<QString, QString> > MediaSink_sV::parseOptions(const QString &options)
{
    QList<QPair<QString, QString> > result;
    if (options.trimmed().isEmpty()) {
        return result;
    }
    Dict dict;
    const int err = av_dict_parse_string(dict.get(), options.trimmed().toUtf8().constData(), "=", ":", 0);
    if (err < 0) {
        throw MediaError_sV(QObject::tr("Invalid encoder options \"%1\": expected key=value:key=value (%2).")
                            .arg(options, errorText(err)));
    }
    const AVDictionaryEntry *entry = nullptr;
    while ((entry = av_dict_iterate(dict.dict(), entry)) != nullptr) {
        result << qMakePair(QString::fromUtf8(entry->key), QString::fromUtf8(entry->value));
    }
    return result;
}

MediaSink_sV::MediaSink_sV(const QString &filename, QSize size, int rateNum, int rateDen, Preset preset,
                           const QString &options, bool resumable) :
    d(new Private)
{
    quietLog();
    d->filename = filename;
    const EncoderSettings s = settings(preset);
    const QList<QPair<QString, QString> > userOptions = parseOptions(options);

    if (rateNum <= 0 || rateDen <= 0) {
        throw MediaError_sV(QObject::tr("Invalid frame rate %1/%2 for %3.").arg(rateNum).arg(rateDen).arg(filename));
    }
    const AVCodec *codec = avcodec_find_encoder_by_name(s.encoder.toLatin1().constData());
    if (codec == nullptr) {
        throw MediaError_sV(QObject::tr("The encoder %1 for %2 is not available in this FFmpeg build.")
                            .arg(s.encoder, presetName(preset)));
    }

    AVFormatContext *raw = nullptr;
    int err = avformat_alloc_output_context2(&raw, nullptr, nullptr, filename.toUtf8().constData());
    if (err < 0 || raw == nullptr) {
        throw MediaError_sV(QObject::tr("No video format is known for the file extension of %1 (%2). Use e.g. .%3.")
                            .arg(filename, errorText(err), defaultExtension(preset)));
    }
    d->output.reset(raw);
    if (avformat_query_codec(d->output->oformat, codec->id, FF_COMPLIANCE_NORMAL) == 0) {
        throw MediaError_sV(QObject::tr("The format of %1 (%2) cannot hold %3 video. Use a .%4 file.")
                            .arg(filename, QString::fromLatin1(d->output->oformat->long_name),
                                 presetName(preset), defaultExtension(preset)));
    }

    const AVPixelFormat pixFmt = av_get_pix_fmt(s.pixelFormat.toLatin1().constData());
    const AVPixFmtDescriptor *desc = av_pix_fmt_desc_get(pixFmt);
    // Round down to what the chroma subsampling allows
    const int wAlign = 1 << desc->log2_chroma_w;
    const int hAlign = 1 << desc->log2_chroma_h;
    d->size = QSize(qMax(wAlign, size.width() / wAlign * wAlign), qMax(hAlign, size.height() / hAlign * hAlign));

    d->encoder.reset(avcodec_alloc_context3(codec));
    AVCodecContext *c = d->encoder.get();
    c->width = d->size.width();
    c->height = d->size.height();
    c->pix_fmt = pixFmt;
    c->framerate = AVRational{rateNum, rateDen};
    c->time_base = av_inv_q(c->framerate);
    c->sample_aspect_ratio = AVRational{1, 1};
    c->thread_count = 0;
    if (desc->flags & AV_PIX_FMT_FLAG_RGB) {
        c->colorspace = AVCOL_SPC_RGB;
        c->color_range = AVCOL_RANGE_JPEG;
    } else {
        c->colorspace = AVCOL_SPC_BT709;
        c->color_range = AVCOL_RANGE_MPEG;
    }
    c->color_primaries = AVCOL_PRI_BT709;
    c->color_trc = AVCOL_TRC_BT709;
    if (d->output->oformat->flags & AVFMT_GLOBALHEADER) {
        c->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    Dict codecOptions;
    for (const auto &option : s.options) {
        av_dict_set(codecOptions.get(), option.first.toUtf8().constData(), option.second.toUtf8().constData(), 0);
    }
    if (resumable && (preset == H264 || preset == HEVC || preset == HEVC10)) {
        // A keyframe every 2 s; x265 uses open groups of pictures by default
        const int gop = qMax(1, int(std::lround(2.0 * rateNum / rateDen)));
        av_dict_set(codecOptions.get(), "g", QString::number(gop).toLatin1().constData(), 0);
        if (preset != H264) {
            av_dict_set(codecOptions.get(), "x265-params", "log-level=error:open-gop=0", 0);
        }
    }
    for (const auto &option : userOptions) {
        av_dict_set(codecOptions.get(), option.first.toUtf8().constData(), option.second.toUtf8().constData(), 0);
    }
    err = avcodec_open2(c, codec, codecOptions.get());
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Opening the encoder %1").arg(s.encoder), filename, err);
    }
    // avcodec_open2 leaves the options it did not know in the dictionary
    if (av_dict_count(codecOptions.dict()) > 0) {
        QStringList unknown;
        const AVDictionaryEntry *entry = nullptr;
        while ((entry = av_dict_iterate(codecOptions.dict(), entry)) != nullptr) {
            unknown << QString::fromUtf8(entry->key);
        }
        throw MediaError_sV(QObject::tr("Unknown encoder option for %1 in %2: %3")
                            .arg(s.encoder, filename, unknown.join(", ")));
    }

    d->stream = avformat_new_stream(d->output.get(), nullptr);
    if (d->stream == nullptr) {
        throw MediaError_sV::fromAv(QObject::tr("Creating the video stream"), filename, AVERROR(ENOMEM));
    }
    err = avcodec_parameters_from_context(d->stream->codecpar, c);
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Creating the video stream"), filename, err);
    }
    d->stream->time_base = c->time_base;
    d->stream->avg_frame_rate = c->framerate;
    d->stream->r_frame_rate = c->framerate;
    if (codec->id == AV_CODEC_ID_HEVC && isMp4Family(d->output->oformat)) {
        // hvc1 plays in QuickTime and on Apple devices; hev1 does not
        d->stream->codecpar->codec_tag = MKTAG('h', 'v', 'c', '1');
    }

    if (!(d->output->oformat->flags & AVFMT_NOFILE)) {
        err = avio_open(&d->output->pb, filename.toUtf8().constData(), AVIO_FLAG_WRITE);
        if (err < 0) {
            throw MediaError_sV::fromAv(QObject::tr("Opening the output file"), filename, err);
        }
    }
    if (resumable) {
        // Each fragment reaches the file when it is complete, not when the next one fills the buffer
        d->output->flags |= AVFMT_FLAG_FLUSH_PACKETS;
    }
    Dict muxerOptions;
    if (isMp4Family(d->output->oformat)) {
        av_dict_set(muxerOptions.get(), "movflags",
                    resumable ? "+frag_keyframe+empty_moov+default_base_moof" : "+faststart", 0);
    }
    err = avformat_write_header(d->output.get(), muxerOptions.get());
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Writing the video header"), filename, err);
    }

    d->frame.reset(av_frame_alloc());
    d->packet.reset(av_packet_alloc());
    d->frame->format = c->pix_fmt;
    d->frame->width = c->width;
    d->frame->height = c->height;
    d->frame->color_range = c->color_range;
    d->frame->colorspace = c->colorspace;
    d->frame->color_primaries = c->color_primaries;
    d->frame->color_trc = c->color_trc;
    err = av_frame_get_buffer(d->frame.get(), 0);
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Allocating a video frame"), filename, err);
    }
}

MediaSink_sV::~MediaSink_sV()
{
    if (!d->finished && d->output && d->output->pb != nullptr) {
        try {
            finish();
        } catch (Error_sV &err) {
            qWarning() << "Finishing" << d->filename << "failed:" << err.message();
        }
    }
}

QSize MediaSink_sV::size() const
{
    return d->size;
}

QString MediaSink_sV::encoderName() const
{
    return QString::fromLatin1(d->encoder->codec->name);
}

int64_t MediaSink_sV::framesWritten() const
{
    return d->written;
}

void MediaSink_sV::write(const QImage &image) noexcept(false)
{
    if (d->finished) {
        throw MediaError_sV(QObject::tr("%1 is already finished.").arg(d->filename));
    }
    const QImage rgb = image.format() == QImage::Format_RGB32 || image.format() == QImage::Format_ARGB32
            ? image : image.convertToFormat(QImage::Format_RGB32);
    int err = av_frame_make_writable(d->frame.get());
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Allocating a video frame"), d->filename, err);
    }
    // QImage::Format_RGB32 is 0xffRRGGBB in native byte order, which is AV_PIX_FMT_RGB32
    d->sws.reset(sws_getCachedContext(d->sws.release(), rgb.width(), rgb.height(), AV_PIX_FMT_RGB32,
                                      d->frame->width, d->frame->height, AVPixelFormat(d->frame->format),
                                      SWS_BICUBIC, nullptr, nullptr, nullptr));
    if (!d->sws) {
        throw MediaError_sV(QObject::tr("Cannot convert frames of %1×%2 for %3.")
                            .arg(rgb.width()).arg(rgb.height()).arg(d->filename));
    }
    const int *bt709 = sws_getCoefficients(SWS_CS_ITU709);
    sws_setColorspaceDetails(d->sws.get(), bt709, 1, bt709, d->frame->color_range == AVCOL_RANGE_JPEG ? 1 : 0,
                             0, 1 << 16, 1 << 16);
    const uint8_t *src[4] = {rgb.constBits(), nullptr, nullptr, nullptr};
    const int srcStride[4] = {int(rgb.bytesPerLine()), 0, 0, 0};
    sws_scale(d->sws.get(), src, srcStride, 0, rgb.height(), d->frame->data, d->frame->linesize);

    d->frame->pts = d->written;
    err = avcodec_send_frame(d->encoder.get(), d->frame.get());
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Encoding the video"), d->filename, err);
    }
    d->writePackets();
    d->written++;
}

int MediaSink_sV::bitDepth() const
{
    return av_pix_fmt_desc_get(AVPixelFormat(d->frame->format))->comp[0].depth;
}

void MediaSink_sV::write(const cv::Mat &bgr16) noexcept(false)
{
    CV_Assert(bgr16.type() == CV_16UC3);
    if (bitDepth() <= 8) {
        write(toQImage(bgr16));
        return;
    }
    if (d->finished) {
        throw MediaError_sV(QObject::tr("%1 is already finished.").arg(d->filename));
    }
    int err = av_frame_make_writable(d->frame.get());
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Allocating a video frame"), d->filename, err);
    }
    d->sws.reset(sws_getCachedContext(d->sws.release(), bgr16.cols, bgr16.rows, AV_PIX_FMT_BGR48LE,
                                      d->frame->width, d->frame->height, AVPixelFormat(d->frame->format),
                                      SWS_BICUBIC | SWS_ACCURATE_RND, nullptr, nullptr, nullptr));
    if (!d->sws) {
        throw MediaError_sV(QObject::tr("Cannot convert frames of %1×%2 for %3.")
                            .arg(bgr16.cols).arg(bgr16.rows).arg(d->filename));
    }
    const int *bt709 = sws_getCoefficients(SWS_CS_ITU709);
    sws_setColorspaceDetails(d->sws.get(), bt709, 1, bt709, d->frame->color_range == AVCOL_RANGE_JPEG ? 1 : 0,
                             0, 1 << 16, 1 << 16);
    const cv::Mat src = bgr16.isContinuous() ? bgr16 : bgr16.clone();
    const uint8_t *srcData[4] = {src.data, nullptr, nullptr, nullptr};
    const int srcStride[4] = {int(src.step[0]), 0, 0, 0};
    sws_scale(d->sws.get(), srcData, srcStride, 0, src.rows, d->frame->data, d->frame->linesize);

    d->frame->pts = d->written;
    err = avcodec_send_frame(d->encoder.get(), d->frame.get());
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Encoding the video"), d->filename, err);
    }
    d->writePackets();
    d->written++;
}

void MediaSink_sV::finish() noexcept(false)
{
    if (d->finished) {
        return;
    }
    d->finished = true;
    int err = avcodec_send_frame(d->encoder.get(), nullptr);
    if (err < 0 && err != AVERROR_EOF) {
        throw MediaError_sV::fromAv(QObject::tr("Encoding the video"), d->filename, err);
    }
    d->writePackets();
    err = av_write_trailer(d->output.get());
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Writing the end of the video"), d->filename, err);
    }
    if (!(d->output->oformat->flags & AVFMT_NOFILE)) {
        err = avio_closep(&d->output->pb);
        if (err < 0) {
            throw MediaError_sV::fromAv(QObject::tr("Closing the video"), d->filename, err);
        }
    }
}
