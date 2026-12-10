/*
slowmoUI is a user interface for slowmoVideo.

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "playback.h"

#include "project/project_sV.h"
#include "project/projectPreferences_sV.h"
#include "project/abstractFrameSource_sV.h"
#include "project/previewInterpolator_sV.h"
#include "project/previewLoader_sV.h"
#include "lib/defs_sV.hpp"

#include <QtCore/QDebug>
#include <QtCore/QMap>
#include <QtCore/QMutex>
#include <QtCore/QThread>
#include <QtCore/QWaitCondition>
#include <QtConcurrent/QtConcurrentRun>
#include <QtCore/QFutureWatcher>

/// Computes smooth preview frames a few frames ahead of the frame shown
class SmoothPreviewWorker : public QThread
{
public:
    static const int Ahead = 6;

    SmoothPreviewWorker(AbstractFrameSource_sV *source, const QList<float> &positions, int current) :
        m_source(source), m_positions(positions), m_current(current) {}

    ~SmoothPreviewWorker() override
    {
        requestInterruption();
        {
            QMutexLocker lock(&m_mutex);
            m_wake.wakeAll();
        }
        wait();
    }

    /// The frame at \c index if it is ready (null otherwise); computes from \c index+1 on
    QImage take(int index)
    {
        QMutexLocker lock(&m_mutex);
        const QImage image = m_done.value(index);
        m_current = index;
        for (auto it = m_done.begin(); it != m_done.end(); ) {
            it = it.key() <= index ? m_done.erase(it) : std::next(it);
        }
        m_wake.wakeAll();
        return image;
    }

protected:
    void run() override
    {
        PreviewInterpolator_sV interpolator(m_source);
        while (!isInterruptionRequested()) {
            int next = -1;
            {
                QMutexLocker lock(&m_mutex);
                for (int i = m_current + 1; i <= m_current + Ahead && i < m_positions.size(); i++) {
                    if (!m_done.contains(i)) {
                        next = i;
                        break;
                    }
                }
                if (next < 0) {
                    m_wake.wait(&m_mutex);
                    continue;
                }
            }
            QImage image;
            try {
                image = interpolator.frameAt(m_positions.at(next));
            } catch (Error_sV &err) {
                qWarning() << "Smooth preview of position" << m_positions.at(next) << ":" << err.message();
            }
            QMutexLocker lock(&m_mutex);
            if (next > m_current) {
                // A null image (error) is stored too, so the frame is not computed again
                m_done.insert(next, image);
            }
        }
    }

private:
    AbstractFrameSource_sV *m_source;
    const QList<float> m_positions;
    QMutex m_mutex;
    QWaitCondition m_wake;
    QMap<int, QImage> m_done;
    int m_current;
};

Playback::Playback(QObject *parent) :
    QObject(parent)
{
    m_timer.setSingleShot(true);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &Playback::slotTick);
}

Playback::~Playback()
{
    stopWorker();
    m_seekFuture.waitForFinished();
}

void Playback::setProject(Project_sV *project, PreviewLoader_sV *loader)
{
    stop();
    m_seekId++;
    m_seekFuture.waitForFinished(); // it uses the frame source of the old project
    m_project = project;
    m_loader = loader;
}

void Playback::requestNearest(float position)
{
    if (m_loader != nullptr) {
        m_loader->request(PreviewLoader_sV::CurveMonitor,
                          PreviewInterpolator_sV::nearestIndex(m_project->frameSource(), position));
    }
}

qreal Playback::snapped(qreal outTime) const
{
    return m_project->snapToOutFrame(outTime, false, m_project->preferences()->renderFPS(), nullptr);
}

void Playback::play(qreal outTime)
{
    stop();
    if (m_project == nullptr || m_project->nodes()->size() < 2) {
        emit statusMessage(tr("Nothing to play: the curve needs at least two nodes."), 5000);
        return;
    }
    const Fps_sV fps = m_project->preferences()->renderFPS();
    m_fps = fps.fps();
    const qreal start = m_project->nodes()->startTime();
    const qreal end = m_project->nodes()->endTime();
    qreal from = outTime < start ? start : snapped(outTime);
    if (from + 1/m_fps >= end) {
        from = start;
    }
    // The same output times and source positions as rendering from here to the end of the curve
    m_times = Project_sV::outputTimes(from, end, fps);
    if (m_times.isEmpty()) {
        return;
    }
    m_positions.clear();
    m_positions.reserve(m_times.size());
    for (qreal t : m_times) {
        m_positions << m_project->sourceFrameAt(t);
    }
    m_last = -1;
    m_skipped = 0;
    m_rough = 0;
    m_shown = 0;
    m_lastStatusNs = 0;
    m_playing = true;
    if (m_smooth) {
        startWorker();
    }
    emit playingChanged(true);
    m_clock.start();
    slotTick();
}

void Playback::stop()
{
    if (m_playing) {
        finish(false);
    }
}

void Playback::seek(qreal outTime)
{
    stop();
    if (m_project == nullptr || m_project->nodes()->size() < 2) {
        return;
    }
    const qreal t = snapped(qBound(m_project->nodes()->startTime(), outTime, m_project->nodes()->endTime()));
    const float position = m_project->sourceFrameAt(t);
    qDebug().noquote() << QString("Playback: output time %1 s, source position %2 (frame %3)")
                          .arg(t, 0, 'f', 4).arg(position, 0, 'f', 3)
                          .arg(PreviewInterpolator_sV::nearestIndex(m_project->frameSource(), position));
    emit positionChanged(t);
    // The nearest frame first; with smooth preview, the interpolated one replaces it when it is ready
    requestNearest(position);
    const int id = ++m_seekId;
    if (m_smooth) {
        AbstractFrameSource_sV *source = m_project->frameSource();
        auto *watcher = new QFutureWatcher<QImage>(this);
        connect(watcher, &QFutureWatcher<QImage>::finished, this, [this, watcher, id]() {
            const QImage image = watcher->result();
            watcher->deleteLater();
            if (id == m_seekId && !m_playing && !image.isNull()) {
                if (m_loader != nullptr) {
                    m_loader->cancel(PreviewLoader_sV::CurveMonitor);
                }
                emit frameReady(image);
            }
        });
        m_seekFuture = QtConcurrent::run([source, position]() {
            try {
                return PreviewInterpolator_sV(source).frameAt(position);
            } catch (Error_sV &err) {
                qWarning() << "Smooth preview:" << err.message();
                return QImage();
            }
        });
        watcher->setFuture(m_seekFuture);
    }
}

void Playback::setSmooth(bool smooth)
{
    m_smooth = smooth;
    if (m_playing) {
        if (smooth) {
            startWorker();
        } else {
            stopWorker();
        }
    }
}

void Playback::startWorker()
{
    if (m_worker == nullptr) {
        m_worker = new SmoothPreviewWorker(m_project->frameSource(), m_positions, qMax(0, m_last));
        m_worker->start();
    }
}

void Playback::stopWorker()
{
    delete m_worker;
    m_worker = nullptr;
}

void Playback::slotTick()
{
    if (!m_playing) {
        return;
    }
    const qint64 now = m_clock.nsecsElapsed();
    const int due = int(double(now) * m_fps / 1e9); // the frame that is due now
    if (due >= m_times.size()) {
        finish(true);
        return;
    }
    if (due > m_last) {
        // Frames between the last one shown and this one are late: skip them
        m_skipped += due - m_last - 1;
        show(due);
        m_last = due;
    }
    const qint64 nextNs = qint64((m_last + 1) * 1e9 / m_fps);
    const qint64 waitNs = nextNs - m_clock.nsecsElapsed();
    m_timer.start(int(qMax<qint64>(0, (waitNs + 999999) / 1000000)));

    if (m_smooth && now - m_lastStatusNs > 1000000000 && m_shown > 0) {
        m_lastStatusNs = now;
        const double share = 100.0 * m_rough / m_shown;
        if (share >= 1) {
            emit statusMessage(tr("Smooth preview is behind: %1 % of the frames so far were shown "
                                  "without interpolation.").arg(share, 0, 'f', 1), 2000);
        }
    }
}

void Playback::show(int index)
{
    QImage image;
    if (m_worker != nullptr) {
        image = m_worker->take(index);
        // The worker starts with the next frame, so the first one is never interpolated
        if (image.isNull() && m_shown > 0) {
            m_rough++;
        }
    }
    m_shown++;
    emit positionChanged(m_times.at(index));
    if (!image.isNull()) {
        if (m_loader != nullptr) {
            m_loader->cancel(PreviewLoader_sV::CurveMonitor);
        }
        emit frameReady(image);
    } else {
        requestNearest(m_positions.at(index));
    }
    if (m_loader != nullptr && m_worker == nullptr) {
        // Read ahead, so that the next frames are in memory when they are due
        QList<int> ahead;
        for (int i = index + 1; i < m_positions.size() && i <= index + 4; i++) {
            ahead << PreviewInterpolator_sV::nearestIndex(m_project->frameSource(), m_positions.at(i));
        }
        m_loader->prefetch(ahead);
    }
}

void Playback::finish(bool atEnd)
{
    m_timer.stop();
    m_playing = false;
    stopWorker();
    const double seconds = m_clock.nsecsElapsed() / 1e9;
    const int frames = m_last + 1;
    QString summary = tr("Played %1 frames in %2 s (%3 s of output), %4 skipped")
            .arg(frames).arg(seconds, 0, 'f', 3).arg(frames / m_fps, 0, 'f', 3).arg(m_skipped);
    if (m_smooth && m_shown > 0) {
        summary += tr(", %1 % without interpolation").arg(100.0 * m_rough / m_shown, 0, 'f', 1);
    }
    qInfo().noquote() << "Playback:" << summary << (atEnd ? "(end of curve)" : "(stopped)");
    if (atEnd) {
        emit positionChanged(m_project->nodes()->endTime());
    }
    emit statusMessage(summary + ".", 5000);
    emit playingChanged(false);
}
