#include "config.h"

#include "video_enc.h"

VideoWriter* CreateVideoWriter( const char* filename, int width, int height,double fps,const char* codec)
{
	return CreateVideoWriter_FFMPEG(filename,width, height,fps,codec);
}

int WriteFrame( VideoWriter* writer, const QImage& frame)
{
    return writer ? writer->writeFrame(frame) : 0;
}

int exportFrames(VideoWriter* writer,QString filepattern,int first,RenderTask_sV *progress)
{
    return writer ? writer->exportFrames(filepattern,first,progress) : 0;
}

void ReleaseVideoWriter( VideoWriter** pwriter )
{
    if( pwriter && *pwriter ) {
        delete *pwriter;
        *pwriter = 0;
    }
}
