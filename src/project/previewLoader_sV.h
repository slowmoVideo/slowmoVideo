/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef PREVIEWLOADER_SV_H
#define PREVIEWLOADER_SV_H

#include <QCache>
#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QList>
#include <QObject>

#include <condition_variable>
#include <functional>
#include <map>
#include <mutex>
#include <thread>

class AbstractFrameSource_sV;

/**
  \brief Loads preview frames for the monitors in a background thread (spec 007, H2)

  The UI thread never decodes. Each monitor is a channel; a request replaces the pending
  request of its channel ("latest wins"), so moving the mouse over many frames does not build
  up a queue. A request that is running finishes, then the newest pending one is loaded. The
  result is delivered through frameReady() on the thread of this object, and only if it is
  still the newest request of its channel.

  The last AbstractFrameSource_sV::previewCacheSize() frames are kept, and requests for them
  are answered at once.

  Frames that are not ready yet (their proxy segment is being built) are reported through
  frameNotReady(); retryNotReady() requests them again.

  Set the environment variable \c SV_PREVIEW_TIMING=1 to log the time from request to delivery.
  */
class PreviewLoader_sV : public QObject
{
    Q_OBJECT
public:
    enum Channel {
        InputMonitor = 0,
        CurveMonitor = 1
    };

    /**
      \param load Returns the frame, or a null image if it is not ready. Called in the loader thread.
      \param available Returns whether the frame is ready; called in the loader thread. If it
             is empty, a null image from \c load means "not ready".
      */
    PreviewLoader_sV(std::function<QImage(int)> load, std::function<bool(int)> available = {},
                     QObject *parent = nullptr);
    /// Loads AbstractFrameSource_sV::previewFrame(); the source must outlive the loader
    explicit PreviewLoader_sV(AbstractFrameSource_sV *source, QObject *parent = nullptr);
    /// Waits for a running load
    ~PreviewLoader_sV() override;

    /// Requests \c frame for \c channel; replaces a pending request of the channel
    void request(int channel, int frame);
    /**
      Loads these frames when no request is pending, e.g. for playback read-ahead, so that the
      next requests are fast. Replaces the previous list.
      */
    void prefetch(const QList<int> &frames);
    /// Drops the pending request of \c channel; a running one is not delivered
    void cancel(int channel);
    /// Requests the frames that were reported as not ready again
    void retryNotReady();

    /// Number of frames loaded (decoded) so far, without prefetching
    int loadCount() const;
    /// True when no request is pending or running (for tests)
    bool idle() const;

signals:
    void frameReady(int channel, int frame, const QImage &image);
    void frameNotReady(int channel, int frame);

private:
    struct Result {
        int channel;
        int frame;
        QImage image;
        bool ready;
    };

    std::function<QImage(int)> m_load;
    std::function<bool(int)> m_available;

    // Shared with the loader thread
    mutable std::mutex m_mutex;
    std::condition_variable m_wake;
    std::map<int, int> m_pending;   ///< Channel → frame
    QList<int> m_prefetch;
    bool m_running = false;
    bool m_stop = false;
    int m_loads = 0;

    // UI thread only
    QCache<int, QImage> m_cache;    ///< The last frames loaded, shown at once when requested again
    QHash<int, int> m_latest;       ///< Channel → newest requested frame
    QHash<int, int> m_notReady;     ///< Channel → frame that was not ready
    QHash<int, qint64> m_requested; ///< Channel → time of the request (SV_PREVIEW_TIMING)
    QElapsedTimer m_clock;
    bool m_timing;

    std::thread m_thread;

    void run();
    void deliver(const Result &result);
};

#endif // PREVIEWLOADER_SV_H
