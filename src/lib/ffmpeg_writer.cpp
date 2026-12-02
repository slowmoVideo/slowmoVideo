/*
 * class to export a movie using ffmpeg
*/
#include <QtCore/QCoreApplication>
#include <QtCore/QProcess>
#include <QtCore/QSettings>
#include <QImage>
#include <QtCore/QRegularExpression>
#include <QtCore/QTimer>
    
#include "video_enc.h"
#include "ffmpeg_writer.h"
#include "defs_sV.hpp"
// for reporting
#include "../project/renderTask_sV.h"
    
const QRegularExpression VideoFFMPEG::regexFrameNumber("frame=\\s*(\\d+)");

VideoFFMPEG::VideoFFMPEG(int width,int height,double fps,const char *vcodec,const char* vquality,const char *filename)
{
	
	m_filename = strdup(filename);
	if (vcodec != 0)
		m_vcodec = strdup(vcodec);
	else 
		m_vcodec = strdup("libx264"); // -b:v 5000k
	
	Fps_sV m_fps(fps);
	movieFPS = fps;
	mHeight = height;
	mWidth = width;

    process = 0;
}

VideoFFMPEG::~VideoFFMPEG()
{
	//TODO:
	//m_dirFramesOrig.rmdir(".");
	if (process != 0) {
		if (process->state() == QProcess::Running) {
			abort();
			process->waitForFinished();
		}
	}
	free(m_vcodec);
	free(m_filename);
}

#pragma mark -
    
int VideoFFMPEG::writeFrame(const QImage& frame)
{
    // Not supported: frames are written as images and encoded by exportFrames().
    Q_UNUSED(frame);
    return (-1);
}

int VideoFFMPEG::exportFrames(QString filepattern,int first,RenderTask_sV *progress)
{
	QSettings settings;

	qDebug() << "exporting frame from : " << filepattern << " to " << m_filename;

	QStringList args;

	args << "-r" << QString::number(movieFPS);
	args << "-f" << "image2";
	if (first != 0)
		args << "-start_number" << QString::number(first);
	args << "-i" << filepattern;
	args << "-vcodec" << m_vcodec;
	args << "-s" << QString("%1x%2").arg(QString::number(mWidth), QString::number(mHeight));
	args << m_filename;
   
        qDebug() << "Arguments: " << args;

	this->progress = progress;
	last = 0;
	process = new QProcess;
	//QObject::connect(process, SIGNAL(started()), this, SLOT(processStarted()));
	QObject::connect(process, SIGNAL(finished(int,QProcess::ExitStatus)), this, SLOT(encodingFinished(int)));
	QObject::connect(process,SIGNAL(readyReadStandardOutput()),this,SLOT(readOutput()));
	QObject::connect(process,SIGNAL(readyReadStandardError()),this,SLOT(readOutput()));
  QObject::connect(process, SIGNAL(errorOccurred(QProcess::ProcessError)),
            this, SLOT(ffmpegError(QProcess::ProcessError)));

  QObject::connect(process, SIGNAL(stateChanged(QProcess::ProcessState)), this, SLOT(process_state_changed()));

	process->start(settings.value("binaries/ffmpeg", "ffmpeg").toString(), args);
	if (!process->waitForStarted()) {
		qDebug() << "can't start encoding !";
	  process->deleteLater();
	  process = 0;
		return 1;
	}

	// warn: default timeout at 30s !
	process->waitForFinished(-1); // let time goes on !
	qDebug() << process->readAllStandardOutput();
    	qDebug() << process->readAllStandardError();
	process->terminate();
	qDebug() << "exit : " << process->exitStatus();

	delete process;
	process = 0;
	return 0;
}

#pragma mark -
#pragma mark C bridge
void VideoFFMPEG::process_state_changed()
{
    if (process->state() == QProcess::Starting) {
        qDebug() << "Process is starting up...";
    }
    if (process->state() == QProcess::Running) {
        qDebug() << "Process is now running.";
    }
    if (process->state() == QProcess::NotRunning) {
        qDebug() << "Process is finished running.";
    }
}

void VideoFFMPEG::processStarted()
{
	qDebug() << "process started";
}

void VideoFFMPEG::readOutput()
{
	//qDebug() << "process read";
	QString line = process->readAllStandardOutput();
	//qDebug() << "got [" << line << "]";
	line = process->readAllStandardError();
 
	// Use the last progress line
	QRegularExpressionMatch m;
	for (auto it = regexFrameNumber.globalMatch(line); it.hasNext(); ) {
		m = it.next();
	}
    	if (m.hasMatch()) {
		progress->stepProgress(m.captured(1).toInt()-last);
		last = m.captured(1).toInt();
    	}
	//qDebug() << "got " << line;
    //TODO: may check if we need to stop/cancel here
    // qprocess->kill() ?
}

void VideoFFMPEG::ffmpegError(QProcess::ProcessError error)
{
				qDebug() << "ffmpeg finish with error : " << error;
}

void VideoFFMPEG::encodingFinished(int error) 
{
	if (error != 0)
		qDebug() << "process finish with error : " << error;
}

VideoWriter* CreateVideoWriter_FFMPEG( const char* filename, int width, int height, double fps, const char *codec)
{
        VideoFFMPEG*  driver=  new VideoFFMPEG	(width,height,fps,codec,0,filename);
        return driver;
}

