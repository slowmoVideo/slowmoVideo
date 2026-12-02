/*
slowmoVideo creates slow-motion videos from normal-speed videos.
Copyright (C) 2014  Valery brasseur  <vbrasseur@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/


#include "videoInfo_sV.h"

#include <QtCore/QRegularExpression>
#include "defs_sV.hpp"
#include <QtCore>
#include <QtCore/QSettings>
#include <QObject>


/**
 * get information from video file
 */
VideoInfoSV getInfo(const char filename[])
{
    qDebug() << "Reading info for file " << filename;
    //flush(stdout);

	QProcess ffmpeg;
    QSettings settings;
	QString prog = settings.value("binaries/ffmpeg", "ffmpeg").toString();
	QStringList args;
	args << "-i" << filename;
	args << "-f" << "null";
    args << "/dev/null";

    ffmpeg.start(prog, args);
    ffmpeg.waitForFinished(-1);
    QString videoInfo = ffmpeg.readAllStandardError();
    ffmpeg.close();

    return parseVideoInfo(videoInfo);
}

/**
 * parse the stderr output of ffmpeg -i <file> -f null /dev/null
 */
VideoInfoSV parseVideoInfo(const QString &videoInfo)
{
    VideoInfoSV info;
    info.frameRateNum = 0;
    info.frameRateDen = 0;
    info.streamsCount = -1;
    info.framesCount = 0;

    double videorate;
    double duration;
  
     // Example of output from 0.7 and up releases
    // Stream #0:0: Video: mpeg4 (Simple Profile) (DX50 / 0x30355844), yuv420p, 400x240 [SAR 1:1 DAR 5:3], 23 tbr, 23 tbn, 23 tbc    
    //  Duration: 00:00:11.13, start: 0.000000, bitrate: 6338 kb/s
    // Stream #0.0(eng): Video: mpeg4 (Main Profile), yuv420p, 1280x720 [PAR 1:1 DAR 16:9], 6309 kb/s, 30.69 fps, 90k tbn, 300 tbc
    /* prefer use of :
     avconv -i ~/Videos/MOV_0010.MP4 -f null /dev/nul
     frame=  336 fps=  0 q=0.0 Lsize=       0kB time=10.92 bitrate=   0.0kbits/s
     video:0kB audio:696kB global headers:0kB muxing overhead -100.000000%
     use frame= for fnum
     use  time= divide by frame for fps
     */
    
    qDebug() << "output : " << videoInfo;
    
    // find the source resolution
    //QRegExp rx("Stream.*Video:.*(([0-9]{2,5})x([0-9]{2,5}))");
    // QRegExp (Qt 5) let '.' match newlines; keep that behaviour.
    const auto dotAll = QRegularExpression::DotMatchesEverythingOption;
    // First WxH after "Video:". (A greedy ".*" before the width cut off its leading digits.)
    QRegularExpression rx("Stream.*Video:.*?\\b([1-9][0-9]*)x([1-9][0-9]*)\\b", dotAll);
    //QRegExp rx("Stream.*Video:.*(\\d{2,})x(\\d{2,}).*");
    //rx.setMinimal(true);
    QRegularExpressionMatch m = rx.match(videoInfo);
    if (!m.hasMatch()) {
        qDebug() << "Could not find size.";
        return info;
    }

    info.width = m.captured(1).toInt();
    info.height = m.captured(2).toInt();
  
    // find the duration
    //rx.setPattern("Duration: (([0-9]+):([0-9]{2}):([0-9]{2}).([0-9]+))");
    rx.setPattern("Duration: ([0-9]*):([0-9]*):([0-9]*\\.[0-9]*)");
    m = rx.match(videoInfo);
    if (!m.hasMatch()) {
        qDebug() << "Could not find duration of stream.";
        return info;
    }

    int hours = m.captured(1).toInt();
    int minutes = m.captured(2).toInt();
    double seconds = m.captured(3).toDouble();
    
    duration = 3600*hours + 60*minutes + seconds;

    // container rate
    // QRegExp::setMinimal(true) made all quantifiers non-greedy.
    const auto minimal = dotAll | QRegularExpression::InvertedGreedinessOption;
    rx = QRegularExpression("([0-9\\.]+) fps", minimal);
    m = rx.match(videoInfo);
    if (m.hasMatch())  {
        videorate = m.captured(1).toDouble();
    } else {
	rx = QRegularExpression("Video:.*, ([0-9]*\\.?[0-9]+) tbn", minimal);
	m = rx.match(videoInfo);
	if (m.hasMatch())  {
		videorate = m.captured(1).toDouble();
	} else {
        videorate = 0;
    }
    }
    
    info.framesCount = duration * videorate;
    qDebug() << "calculated framesCount : " << info.framesCount << "with :" << duration << " and " << videorate;
    
    // TODO: correct time
    // Lazy only between the two numbers. (The Qt 5 version was lazy everywhere,
    // which made the frame number capture only its first digit.)
    rx = QRegularExpression("frame=\\s*(\\d+).*?time=(\\d+)", dotAll);
    
    // Use the last match (progress line written at the end)
    m = QRegularExpressionMatch();
    for (auto it = rx.globalMatch(videoInfo); it.hasNext(); ) {
        m = it.next();
    }
    qDebug() << "frame" << m.captured(1) << "time " << m.captured(2);
    info.framesCount = m.captured(1).toLong();
    
    Fps_sV fps(videorate);

    info.frameRateNum = fps.num;
    info.frameRateDen = fps.den;

    info.streamsCount = 1;
    return info;
}
