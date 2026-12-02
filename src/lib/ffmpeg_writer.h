/*
 * class to export a movie using ffmpeg
*/

#ifndef _FFMPEG_WRITER
#define _FFMPEG_WRITER

#include <QtCore/QProcess>
#include <QImage>
#include <QtCore/QProcess>
#include <QtCore/QRegularExpression>

#include "video_enc.h"

class VideoFFMPEG : public QObject, public VideoWriter {
    Q_OBJECT

private:
    int mHeight;
    int mWidth;
    double movieFPS;

    char* m_filename;
    char* m_vcodec;
   
    QProcess *process; 
    static const QRegularExpression regexFrameNumber;
    RenderTask_sV *progress;
    int last;
    QString m_stderr; ///< ffmpeg output (end of it) for error messages
    QString m_error;

public:
    VideoFFMPEG(int width,int height,double fps,const char *vcodec,const char* vquality,const char *filename);
    ~VideoFFMPEG();
    
    int writeFrame(const QImage& frame);
    int exportFrames(QString filepattern,int first, RenderTask_sV *progress);
    QString errorMessage() const override { return m_error; }

public slots:
	void processStarted();
	void readOutput();
	void encodingFinished(int);
  void ffmpegError(QProcess::ProcessError error);
    
    private slots:
  void process_state_changed();

};

#endif // _FFMPEG_WRITER
