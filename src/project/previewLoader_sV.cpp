/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "previewLoader_sV.h"
#include "abstractFrameSource_sV.h"

#include <QDebug>
#include <QMetaObject>

PreviewLoader_sV::PreviewLoader_sV(std::function<QImage(int)> load, std::function<bool(int)> available,
                                   QObject *parent) :
    QObject(parent),
    m_load(std::move(load)),
    m_available(std::move(available)),
    m_timing(qEnvironmentVariableIntValue("SV_PREVIEW_TIMING") != 0)
{
    m_cache.setMaxCost(AbstractFrameSource_sV::previewCacheSize());
    m_clock.start();
    m_thread = std::thread([this]() { run(); });
}

PreviewLoader_sV::PreviewLoader_sV(AbstractFrameSource_sV *source, QObject *parent) :
    PreviewLoader_sV([source](int frame) { return source->previewFrame(uint(frame)); },
                     [source](int frame) { return source->previewAvailable(uint(frame)); },
                     parent)
{
}

PreviewLoader_sV::~PreviewLoader_sV()
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_stop = true;
        m_pending.clear();
        m_prefetch.clear();
    }
    m_wake.notify_all();
    m_thread.join();
}

void PreviewLoader_sV::request(int channel, int frame)
{
    m_latest[channel] = frame;
    m_notReady.remove(channel);
    if (m_timing) {
        m_requested[channel] = m_clock.nsecsElapsed();
    }
    if (const QImage *cached = m_cache.object(frame)) {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_pending.erase(channel);
        }
        if (m_timing) {
            qInfo().noquote() << QString("Preview timing: channel %1, frame %2 from memory").arg(channel).arg(frame);
        }
        emit frameReady(channel, frame, *cached);
        return;
    }
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_pending[channel] = frame;
    }
    m_wake.notify_all();
}

void PreviewLoader_sV::prefetch(const QList<int> &frames)
{
    QList<int> missing;
    for (int frame : frames) {
        if (!m_cache.contains(frame)) {
            missing << frame;
        }
    }
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_prefetch = missing;
    }
    m_wake.notify_all();
}

void PreviewLoader_sV::cancel(int channel)
{
    m_latest.remove(channel);
    m_notReady.remove(channel);
    std::lock_guard<std::mutex> lock(m_mutex);
    m_pending.erase(channel);
}

void PreviewLoader_sV::retryNotReady()
{
    const QHash<int, int> waiting = m_notReady;
    for (auto it = waiting.begin(); it != waiting.end(); ++it) {
        request(it.key(), it.value());
    }
}

int PreviewLoader_sV::loadCount() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_loads;
}

bool PreviewLoader_sV::idle() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_pending.empty() && !m_running;
}

void PreviewLoader_sV::run()
{
    std::unique_lock<std::mutex> lock(m_mutex);
    while (true) {
        m_wake.wait(lock, [this]() { return m_stop || !m_pending.empty() || !m_prefetch.isEmpty(); });
        if (m_stop) {
            return;
        }
        int channel = -1;
        int frame;
        if (!m_pending.empty()) {
            // Requests first; the lowest channel first (there are only a few)
            channel = m_pending.begin()->first;
            frame = m_pending.begin()->second;
            m_pending.erase(m_pending.begin());
            m_loads++;
        } else {
            frame = m_prefetch.takeFirst();
        }
        m_running = true;
        lock.unlock();

        Result result{channel, frame, QImage(), false};
        try {
            result.ready = !m_available || m_available(frame);
            if (result.ready) {
                result.image = m_load(frame);
                result.ready = !result.image.isNull();
            }
        } catch (...) {
            qWarning() << "Preview of frame" << frame << "could not be loaded.";
        }
        QMetaObject::invokeMethod(this, [this, result]() { deliver(result); }, Qt::QueuedConnection);

        lock.lock();
        m_running = false;
    }
}

void PreviewLoader_sV::deliver(const Result &result)
{
    if (result.ready) {
        m_cache.insert(result.frame, new QImage(result.image));
    }
    if (result.channel < 0) {
        return; // prefetched
    }
    if (!m_latest.contains(result.channel) || m_latest.value(result.channel) != result.frame) {
        return; // out of date
    }
    if (m_timing) {
        qInfo().noquote() << QString("Preview timing: channel %1, frame %2 %3 %4 ms after the request")
                             .arg(result.channel).arg(result.frame).arg(result.ready ? "shown" : "not ready")
                             .arg((m_clock.nsecsElapsed() - m_requested.value(result.channel)) / 1e6, 0, 'f', 1);
    }
    if (result.ready) {
        m_notReady.remove(result.channel);
        emit frameReady(result.channel, result.frame, result.image);
    } else {
        m_notReady[result.channel] = result.frame;
        emit frameNotReady(result.channel, result.frame);
    }
}
