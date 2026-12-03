#ifndef INTERPOLATOR_SV_H
#define INTERPOLATOR_SV_H

#include "renderPreferences_sV.h"
#include "project_sV.h"

#include <opencv2/core.hpp>

/**
  \brief Connects the project (frame source, optical flow with edited flow first) to the
  interpolation core in src/interpolation (spec 006, 6a).
  */
class Interpolator_sV
{
public:
    /// Frame at the source position \c frame as \c CV_16UC3 (BGR); a source frame as it is decoded
    static cv::Mat interpolate(Project_sV *project, float frame, const RenderPreferences_sV& prefs) noexcept(false);
    /// Frame at the source position \c frame as \c CV_32FC3 (BGR, 0…1)
    /// \param stop if given and true before a flow is computed: throws Error_sV
    static cv::Mat interpolateMat(Project_sV *project, double frame, InterpolationType interpolation,
                                  FrameSize size, const std::atomic<bool> *stop = nullptr) noexcept(false);

    /// 8-bit image → \c CV_32FC3 (BGR, 0…1)
    static cv::Mat toMat(const QImage &image);
    /// \c CV_32FC3 (BGR, 0…1) → 8-bit image (\c Format_RGB32), rounded
    static QImage toImage(const cv::Mat &mat);
    /// \c CV_16UC3 → \c CV_32FC3 (0…1)
    static cv::Mat toFloat(const cv::Mat &bgr16);
    /// \c CV_32FC3 (0…1) → \c CV_16UC3, rounded and saturated
    static cv::Mat to16(const cv::Mat &mat);
};

#endif // INTERPOLATOR_SV_H
