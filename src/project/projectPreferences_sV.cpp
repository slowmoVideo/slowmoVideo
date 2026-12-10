#include <QtCore/QStandardPaths>
#include "projectPreferences_sV.h"
#include <QtCore/QDir>
#include <QDesktopServices>

ProjectPreferences_sV::ProjectPreferences_sV() :
    m_tagAxis(TagAxis_Source),
    m_viewport_t0(0, 0),
    m_viewport_secRes(50, 50),
    m_canvas_xAxisFPS(24),
    m_snapToFrames(true),
    m_renderSectionMode("full"),
    m_renderFrameSize(FrameSize_Orig),
    m_renderInterpolationType(InterpolationType_Fast),
    m_motionblurType(MotionblurType_Stacking),
    m_renderFPS(24),
    m_imagesOutputDir(QDir::homePath()),
    m_imagesFilenamePattern("rendered-%1.jpg"),
    m_imagesSkipExisting(false),
    m_imagesSixteenBit(false),
    m_vfrNoticeShown(false)
{
    m_videoFilename = (QStandardPaths::writableLocation(QStandardPaths::MoviesLocation)+"/rendered.mp4");

}


TagAxis& ProjectPreferences_sV::lastSelectedTagAxis()
{
    return m_tagAxis;
}

QPointF& ProjectPreferences_sV::viewport_secRes()
{
    return m_viewport_secRes;
}
QPointF& ProjectPreferences_sV::viewport_t0()
{
    return m_viewport_t0;
}
Fps_sV& ProjectPreferences_sV::canvas_xAxisFPS()
{
    return m_canvas_xAxisFPS;
}

FrameSize& ProjectPreferences_sV::renderFrameSize()
{
    return m_renderFrameSize;
}
InterpolationType& ProjectPreferences_sV::renderInterpolationType()
{
    return m_renderInterpolationType;
}
MotionblurType& ProjectPreferences_sV::renderMotionblurType()
{
    return m_motionblurType;
}

QString& ProjectPreferences_sV::renderSectionMode() { return m_renderSectionMode; }
QString& ProjectPreferences_sV::renderStartTag() { return m_renderStartTag; }
QString& ProjectPreferences_sV::renderEndTag() { return m_renderEndTag; }
QString& ProjectPreferences_sV::renderStartTime() { return m_renderStartTime; }
QString& ProjectPreferences_sV::renderEndTime() { return m_renderEndTime; }

Fps_sV& ProjectPreferences_sV::renderFPS() { return m_renderFPS; }
QString& ProjectPreferences_sV::renderTarget() { return m_renderTarget; }

bool& ProjectPreferences_sV::snapToFrames() { return m_snapToFrames; }
bool& ProjectPreferences_sV::imagesSkipExisting() { return m_imagesSkipExisting; }
bool& ProjectPreferences_sV::imagesSixteenBit() { return m_imagesSixteenBit; }
bool& ProjectPreferences_sV::vfrNoticeShown() { return m_vfrNoticeShown; }
QString& ProjectPreferences_sV::imagesOutputDir() { return m_imagesOutputDir; }
QString& ProjectPreferences_sV::imagesFilenamePattern() { return m_imagesFilenamePattern; }

QString& ProjectPreferences_sV::videoFilename() { return m_videoFilename; }
QString& ProjectPreferences_sV::videoCodec() { return m_vcodec; }
QString& ProjectPreferences_sV::videoCodecOptions() { return m_vcodecOptions; }


