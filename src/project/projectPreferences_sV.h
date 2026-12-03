#ifndef PROJECTPREFERENCES_SV_H
#define PROJECTPREFERENCES_SV_H

#include "../lib/defs_sV.hpp"
class ProjectPreferences_sV
{
public:
    ProjectPreferences_sV();

    /**
      \return Reference to the previously selected tag axis
      */
    TagAxis& lastSelectedTagAxis();
    QPointF& viewport_t0();
    QPointF& viewport_secRes();

    Fps_sV& canvas_xAxisFPS();
    /// Snap nodes and tags to output/source frames (on for new and for old projects)
    bool& snapToFrames();

    // Rendering
    QString& renderSectionMode();
    QString& renderStartTag();
    QString& renderEndTag();
    QString& renderStartTime();
    QString& renderEndTime();
    FrameSize& renderFrameSize();
    InterpolationType& renderInterpolationType();
    MotionblurType& renderMotionblurType();
    Fps_sV& renderFPS();
    QString& renderTarget();
    QString& imagesOutputDir();
    QString& imagesFilenamePattern();
    /// Image sequence: do not render frames whose file already exists (#47)
    bool& imagesSkipExisting();
    /// PNG and TIFF frames with 16 bit per channel (spec 006, 6c)
    bool& imagesSixteenBit();
    /// The user was told that the source has a variable frame rate (spec 004, R3)
    bool& vfrNoticeShown();
    QString& videoFilename();
    /// Codec preset: h264, hevc, prores, ffv1 (MediaSink_sV::presetId; spec 004, 4b)
    QString& videoCodec();
    /// Expert encoder options "key=value:key=value" on top of the preset
    QString& videoCodecOptions();



private:
    TagAxis m_tagAxis;
    QPointF m_viewport_t0;
    QPointF m_viewport_secRes;

    Fps_sV m_canvas_xAxisFPS;
    bool m_snapToFrames;

    QString m_renderSectionMode;
    QString m_renderStartTag;
    QString m_renderEndTag;
    QString m_renderStartTime;
    QString m_renderEndTime;
    FrameSize m_renderFrameSize;
    InterpolationType m_renderInterpolationType;
    MotionblurType m_motionblurType;
    Fps_sV m_renderFPS;
    QString m_renderTarget;
	
    QString m_imagesOutputDir;
    QString m_imagesFilenamePattern;
    bool m_imagesSkipExisting;
    bool m_imagesSixteenBit;
    bool m_vfrNoticeShown;
    QString m_videoFilename;
    QString m_vcodec;
    QString m_vcodecOptions;



};

#endif // PROJECTPREFERENCES_SV_H
