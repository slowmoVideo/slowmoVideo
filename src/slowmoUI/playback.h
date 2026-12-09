/*
slowmoUI is a user interface for slowmoVideo.

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef PLAYBACK_H
#define PLAYBACK_H

#include <QtCore/QElapsedTimer>
#include <QtCore/QFuture>
#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QTimer>
#include <QtGui/QImage>

class PreviewLoader_sV;
class Project_sV;
class SmoothPreviewWorker;

/**
  \brief Plays the curve in real time at the render frame rate (spec 003 B14)

  The source position of each output frame is taken from Project_sV::sourceFrameAt(), as when
  rendering. Frames are the nearest preview proxy frames, requested from the PreviewLoader_sV
  (which reads a few frames ahead), or, with smooth preview, interpolated proxy frames computed a
  few frames ahead in a background thread. Nothing is decoded on the UI thread (spec 007, H2).
  A frame that is late is skipped, so playback keeps real time; a smooth frame that is not
  ready yet is replaced by the nearest proxy frame.
  */
class Playback : public QObject
{
    Q_OBJECT
public:
    explicit Playback(QObject *parent = nullptr);
    ~Playback() override;

    /**
      Stops playback; the project must stay valid until the next call. Nearest frames are
      requested from \c loader on the PreviewLoader_sV::CurveMonitor channel; frameReady()
      gives the interpolated ones.
      */
    void setProject(Project_sV *project, PreviewLoader_sV *loader);
    bool isPlaying() const { return m_playing; }
    bool smooth() const { return m_smooth; }

public slots:
    /// Plays from the output frame at or before \c outTime (from the start if at the end)
    void play(qreal outTime);
    void stop();
    /// Shows the frame at the output frame at or before \c outTime (stops playback)
    void seek(qreal outTime);
    void setSmooth(bool smooth);

signals:
    /// Output time of the frame shown
    void positionChanged(qreal outTime);
    /// An interpolated frame (smooth preview); nearest frames come from the loader
    void frameReady(const QImage &image);
    void playingChanged(bool playing);
    /// For the status bar; empty clears it
    void statusMessage(const QString &message, int timeout);

private slots:
    void slotTick();

private:
    Project_sV *m_project = nullptr;
    PreviewLoader_sV *m_loader = nullptr;
    int m_seekId = 0;            ///< Interpolated seek frames of older seeks are dropped
    QFuture<QImage> m_seekFuture; ///< Interpolated seek frame being computed
    bool m_playing = false;
    bool m_smooth = false;

    double m_fps = 0;
    QList<qreal> m_times;        ///< Output times of the frames to play
    QList<float> m_positions;    ///< Their source positions (frames)
    int m_last = -1;             ///< Index of the frame shown last
    int m_skipped = 0;
    int m_rough = 0;             ///< Smooth preview: frames shown without interpolation
    int m_shown = 0;
    qint64 m_lastStatusNs = 0;

    QTimer m_timer;
    QElapsedTimer m_clock;
    SmoothPreviewWorker *m_worker = nullptr;

    void show(int index);
    void finish(bool atEnd);
    void startWorker();
    void stopWorker();
    qreal snapped(qreal outTime) const;
    /// Requests the nearest proxy frame of the source position from the loader
    void requestNearest(float position);
};

#endif // PLAYBACK_H
