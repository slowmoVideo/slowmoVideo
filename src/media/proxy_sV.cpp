/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "proxy_sV.h"
#include "mediaSource_sV.h"
#include "mediaError_sV.h"
#include "avUtil_sV.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <algorithm>
#include <opencv2/imgproc.hpp>

using namespace sVav;

namespace {
const int SegmentLength = 256;
const int ProxyWidth = 480;
/// Time base of the proxy: frame n has the timestamp n (the proxy is addressed by index)
const AVRational ProxyTimeBase = {1, 25};
}

QString Proxy_sV::dirName()
{
    // proxy2: all-intra (spec 007, H2); proxy: GOP 15 (spec 004)
    return "proxy2";
}

QStringList Proxy_sV::oldDirNames()
{
    return {"proxy"};
}

int Proxy_sV::segmentLength() { return SegmentLength; }
int Proxy_sV::width() { return ProxyWidth; }

QSize Proxy_sV::sizeFor(const QSize &source)
{
    if (source.width() <= ProxyWidth) {
        // Even sizes for 4:2:0
        return QSize(source.width() & ~1, source.height() & ~1);
    }
    const int h = int(std::lround(double(source.height()) * ProxyWidth / source.width() / 2)) * 2;
    return QSize(ProxyWidth, qMax(2, h));
}

QString Proxy_sV::segmentPath(const QString &dir, int64_t segment)
{
    return QDir(dir).absoluteFilePath(QString("seg-%1.mkv").arg(segment, 5, 10, QChar('0')));
}

QString Proxy_sV::indexPath(const QString &dir, int64_t segment)
{
    return QDir(dir).absoluteFilePath(QString("seg-%1.idx").arg(segment, 5, 10, QChar('0')));
}

bool Proxy_sV::segmentReady(const QString &dir, int64_t segment)
{
    return QFileInfo::exists(segmentPath(dir, segment));
}

bool Proxy_sV::complete(const QString &dir)
{
    return QFileInfo::exists(QDir(dir).absoluteFilePath("complete"));
}

int64_t Proxy_sV::segmentCount(int64_t frameCount)
{
    return (frameCount + SegmentLength - 1) / SegmentLength;
}


struct ProxyWriter_sV::Private
{
    QString dir;
    QSize size;
    int64_t next = 0;         ///< Index of the next frame
    int64_t segment = -1;     ///< Open segment, -1 if none
    QString tempPath;
    const AVCodec *codec = nullptr;
    FormatPtr output;
    CodecPtr encoder;
    AVStream *stream = nullptr;
    FramePtr frame;
    PacketPtr packet;
    SwsPtr sws;
    int64_t framesInSegment = 0;
};

ProxyWriter_sV::ProxyWriter_sV(const QString &dir, QSize size, int64_t firstFrame) :
    d(new Private)
{
    quietLog();
    d->dir = dir;
    d->size = size;
    d->next = firstFrame;
    Q_ASSERT(firstFrame % SegmentLength == 0);
    d->codec = avcodec_find_encoder_by_name("libx264");
    if (d->codec == nullptr) {
        d->codec = avcodec_find_encoder(AV_CODEC_ID_MJPEG);
    }
    if (d->codec == nullptr) {
        throw MediaError_sV(QObject::tr("Neither libx264 nor an MJPEG encoder is available for the preview video."));
    }
    d->frame.reset(av_frame_alloc());
    d->packet.reset(av_packet_alloc());
    QDir().mkpath(dir);
}

ProxyWriter_sV::~ProxyWriter_sV()
{
    if (d->segment >= 0) {
        // Not finished: discard the incomplete segment
        d->encoder.reset();
        d->output.reset();
        QFile::remove(d->tempPath);
    }
}

QString ProxyWriter_sV::encoderName() const
{
    return QString::fromLatin1(d->codec->name);
}

namespace {
void writePackets(AVCodecContext *encoder, AVFormatContext *output, AVStream *stream, AVPacket *packet,
                  const QString &file)
{
    while (true) {
        int err = avcodec_receive_packet(encoder, packet);
        if (err == AVERROR(EAGAIN) || err == AVERROR_EOF) {
            return;
        }
        if (err < 0) {
            throw MediaError_sV::fromAv(QObject::tr("Encoding the preview"), file, err);
        }
        av_packet_rescale_ts(packet, encoder->time_base, stream->time_base);
        packet->stream_index = stream->index;
        err = av_interleaved_write_frame(output, packet);
        if (err < 0) {
            throw MediaError_sV::fromAv(QObject::tr("Writing the preview"), file, err);
        }
    }
}
}

void ProxyWriter_sV::openSegment()
{
    d->segment = d->next / SegmentLength;
    d->framesInSegment = 0;
    const QString path = Proxy_sV::segmentPath(d->dir, d->segment);
    d->tempPath = QString("%1.%2.part").arg(path).arg(QCoreApplication::applicationPid());

    AVFormatContext *raw = nullptr;
    int err = avformat_alloc_output_context2(&raw, nullptr, "matroska", d->tempPath.toUtf8().constData());
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Creating the preview"), d->tempPath, err);
    }
    d->output.reset(raw);

    d->encoder.reset(avcodec_alloc_context3(d->codec));
    AVCodecContext *c = d->encoder.get();
    c->width = d->size.width();
    c->height = d->size.height();
    c->time_base = ProxyTimeBase;
    c->framerate = av_inv_q(ProxyTimeBase);
    c->gop_size = 1; // all-intra: any frame decodes on its own (spec 007, H2)
    c->thread_count = 0;
    const bool x264 = d->codec->id == AV_CODEC_ID_H264;
    c->pix_fmt = x264 ? AV_PIX_FMT_YUV420P : AV_PIX_FMT_YUVJ420P;
    c->color_range = x264 ? AVCOL_RANGE_MPEG : AVCOL_RANGE_JPEG;
    c->colorspace = AVCOL_SPC_BT709;
    AVDictionary *options = nullptr;
    if (x264) {
        av_dict_set(&options, "crf", "17", 0);
        av_dict_set(&options, "preset", "veryfast", 0);
    } else {
        c->flags |= AV_CODEC_FLAG_QSCALE;
        c->global_quality = FF_QP2LAMBDA * 4;
    }
    if (d->output->oformat->flags & AVFMT_GLOBALHEADER) {
        c->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }
    err = avcodec_open2(c, d->codec, &options);
    av_dict_free(&options);
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Opening the encoder %1 for the preview").arg(d->codec->name),
                                    d->tempPath, err);
    }
    d->stream = avformat_new_stream(d->output.get(), nullptr);
    avcodec_parameters_from_context(d->stream->codecpar, c);
    d->stream->time_base = ProxyTimeBase;

    err = avio_open(&d->output->pb, d->tempPath.toUtf8().constData(), AVIO_FLAG_WRITE);
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Creating the preview"), d->tempPath, err);
    }
    err = avformat_write_header(d->output.get(), nullptr);
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Writing the preview"), d->tempPath, err);
    }

    av_frame_unref(d->frame.get());
    d->frame->format = c->pix_fmt;
    d->frame->width = c->width;
    d->frame->height = c->height;
    d->frame->color_range = c->color_range;
    d->frame->colorspace = c->colorspace;
    err = av_frame_get_buffer(d->frame.get(), 0);
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Allocating a preview frame"), d->tempPath, err);
    }
}

void ProxyWriter_sV::closeSegment()
{
    avcodec_send_frame(d->encoder.get(), nullptr);
    writePackets(d->encoder.get(), d->output.get(), d->stream, d->packet.get(), d->tempPath);
    int err = av_write_trailer(d->output.get());
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Writing the preview"), d->tempPath, err);
    }
    avio_closep(&d->output->pb);
    d->output.reset();
    d->encoder.reset();
    const QString path = Proxy_sV::segmentPath(d->dir, d->segment);
    // The index first: a segment is ready when its file exists
    if (!FrameIndex_sV::scan(d->tempPath).save(Proxy_sV::indexPath(d->dir, d->segment))) {
        qWarning() << "Could not save the index of" << path;
    }
    QFile::remove(path);
    if (!QFile::rename(d->tempPath, path)) {
        throw MediaError_sV(QObject::tr("Could not rename %1 to %2.").arg(d->tempPath, path));
    }
    d->segment = -1;
}

void ProxyWriter_sV::add(const cv::Mat &bgr8) noexcept(false)
{
    CV_Assert(bgr8.type() == CV_8UC3 && bgr8.cols == d->size.width() && bgr8.rows == d->size.height());
    if (d->segment < 0) {
        openSegment();
    }
    int err = av_frame_make_writable(d->frame.get());
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Allocating a preview frame"), d->tempPath, err);
    }
    d->sws.reset(sws_getCachedContext(d->sws.release(), bgr8.cols, bgr8.rows, AV_PIX_FMT_BGR24,
                                      d->frame->width, d->frame->height, AVPixelFormat(d->frame->format),
                                      SWS_BICUBIC, nullptr, nullptr, nullptr));
    const int *bt709 = sws_getCoefficients(SWS_CS_ITU709);
    sws_setColorspaceDetails(d->sws.get(), bt709, 1, bt709, d->frame->color_range == AVCOL_RANGE_JPEG ? 1 : 0,
                             0, 1 << 16, 1 << 16);
    const uint8_t *src[4] = {bgr8.data, nullptr, nullptr, nullptr};
    const int srcStride[4] = {int(bgr8.step[0]), 0, 0, 0};
    sws_scale(d->sws.get(), src, srcStride, 0, bgr8.rows, d->frame->data, d->frame->linesize);
    d->frame->pts = d->framesInSegment;
    err = avcodec_send_frame(d->encoder.get(), d->frame.get());
    if (err < 0) {
        throw MediaError_sV::fromAv(QObject::tr("Encoding the preview"), d->tempPath, err);
    }
    writePackets(d->encoder.get(), d->output.get(), d->stream, d->packet.get(), d->tempPath);
    d->framesInSegment++;
    d->next++;
    if (d->next % SegmentLength == 0) {
        closeSegment();
    }
}

void ProxyWriter_sV::finish() noexcept(false)
{
    if (d->segment >= 0) {
        closeSegment();
    }
    QFile marker(QDir(d->dir).absoluteFilePath("complete"));
    if (marker.open(QIODevice::WriteOnly)) {
        marker.write(QByteArray::number(qint64(d->next)) + "\n");
    }
}


ProxyBuilder_sV::ProxyBuilder_sV(const QString &dir, const QString &videoFile,
                                 std::shared_ptr<const FrameIndex_sV> index, QObject *parent) :
    QThread(parent),
    m_dir(dir),
    m_video(videoFile),
    m_index(std::move(index)),
    m_total(m_index->size()),
    m_done(0),
    m_stop(false)
{
}

ProxyBuilder_sV::ProxyBuilder_sV(const QString &dir, const QStringList &images, QObject *parent) :
    QThread(parent),
    m_dir(dir),
    m_images(images),
    m_total(images.size()),
    m_done(0),
    m_stop(false)
{
}

ProxyBuilder_sV::~ProxyBuilder_sV()
{
    stop();
    wait();
}

void ProxyBuilder_sV::run()
{
    try {
        // Continue after the last finished segment
        int64_t segment = 0;
        while (segment < Proxy_sV::segmentCount(m_total) && Proxy_sV::segmentReady(m_dir, segment)) {
            segment++;
        }
        const int64_t first = segment * Proxy_sV::segmentLength();
        m_done = first;

        if (!m_video.isEmpty()) {
            MediaSource_sV source(m_video, m_index);
            SwsPtr sws;
            QSize size;
            std::unique_ptr<ProxyWriter_sV> writer;
            for (int64_t i = first; i < m_total && !m_stop; i++) {
                const AVFrame *f = source.decode(i);
                const bool swap = source.rotation() % 180 != 0;
                if (!writer) {
                    const QSize display = swap ? QSize(f->height, f->width) : QSize(f->width, f->height);
                    size = Proxy_sV::sizeFor(display);
                    writer.reset(new ProxyWriter_sV(m_dir, size, first));
                }
                // Scale before rotating
                const QSize scaled = swap ? size.transposed() : size;
                sws.reset(sws_getCachedContext(sws.release(), f->width, f->height, swsFormat(f->format),
                                               scaled.width(), scaled.height(), AV_PIX_FMT_BGR24,
                                               SWS_AREA, nullptr, nullptr, nullptr));
                setColorDetails(sws.get(), f);
                cv::Mat small(scaled.height(), scaled.width(), CV_8UC3);
                uint8_t *dst[4] = {small.data, nullptr, nullptr, nullptr};
                int dstStride[4] = {int(small.step[0]), 0, 0, 0};
                sws_scale(sws.get(), f->data, f->linesize, 0, f->height, dst, dstStride);
                if (source.rotation() == 90) {
                    cv::rotate(small, small, cv::ROTATE_90_CLOCKWISE);
                } else if (source.rotation() == 180) {
                    cv::rotate(small, small, cv::ROTATE_180);
                } else if (source.rotation() == 270) {
                    cv::rotate(small, small, cv::ROTATE_90_COUNTERCLOCKWISE);
                }
                writer->add(small);
                m_done = i + 1;
            }
            if (!m_stop) {
                if (!writer) {
                    writer.reset(new ProxyWriter_sV(m_dir, QSize(2, 2), first));
                }
                writer->finish();
            }
        } else {
            std::unique_ptr<ProxyWriter_sV> writer;
            QSize size;
            for (int64_t i = first; i < m_total && !m_stop; i++) {
                QImage image(m_images.at(int(i)));
                if (image.isNull()) {
                    throw MediaError_sV(QObject::tr("Cannot read the image %1.").arg(m_images.at(int(i))));
                }
                if (!writer) {
                    size = Proxy_sV::sizeFor(image.size());
                    writer.reset(new ProxyWriter_sV(m_dir, size, first));
                }
                image = image.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                        .convertToFormat(QImage::Format_RGB888);
                const cv::Mat rgb(image.height(), image.width(), CV_8UC3, image.bits(), image.bytesPerLine());
                cv::Mat bgr;
                cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
                writer->add(bgr);
                m_done = i + 1;
            }
            if (!m_stop && writer) {
                writer->finish();
            }
        }
    } catch (Error_sV &err) {
        m_error = err.message();
        qWarning() << "Preview video:" << m_error;
    }
}


ProxyReader_sV::ProxyReader_sV(const QString &dir) :
    m_dir(dir)
{
}

ProxyReader_sV::~ProxyReader_sV() = default;

bool ProxyReader_sV::available(int64_t frame)
{
    if (frame < 0) {
        return false;
    }
    const size_t segment = size_t(frame / SegmentLength);
    if (segment < m_ready.size() && m_ready[segment]) {
        return true;
    }
    if (!Proxy_sV::segmentReady(m_dir, int64_t(segment))) {
        return false;
    }
    if (segment >= m_ready.size()) {
        m_ready.resize(segment + 1, false);
    }
    m_ready[segment] = true;
    return true;
}

QImage ProxyReader_sV::image(int64_t frame) noexcept(false)
{
    const int64_t segment = frame / SegmentLength;
    auto it = std::find_if(m_open.begin(), m_open.end(), [segment](const Open &o) { return o.segment == segment; });
    if (it == m_open.end()) {
        const QString path = Proxy_sV::segmentPath(m_dir, segment);
        std::shared_ptr<const FrameIndex_sV> &index = m_indexes[segment];
        if (!index) {
            auto loaded = std::make_shared<FrameIndex_sV>();
            if (!loaded->load(Proxy_sV::indexPath(m_dir, segment))) {
                *loaded = FrameIndex_sV::scan(path);
            }
            index = loaded;
        }
        if (int(m_open.size()) >= openSegments()) {
            m_open.pop_back();
        }
        m_open.push_front(Open{segment, std::make_unique<MediaSource_sV>(path, index, true)});
        m_opens++;
    } else if (it != m_open.begin()) {
        m_open.splice(m_open.begin(), m_open, it);
    }
    MediaSource_sV *source = m_open.front().source.get();
    return source->image(qMin(frame % SegmentLength, source->frameCount() - 1));
}
