#include "interpolator_sV.h"
#include "abstractFrameSource_sV.h"
#include "flowField_sV.h"
#include "../interpolation/frameInterpolator_sV.h"

#include <QtCore/QObject>

#include <opencv2/imgproc.hpp>

namespace {

FrameInterpolator_sV::Mode mode(InterpolationType interpolation)
{
    switch (interpolation) {
    case InterpolationType_Blend:
        return FrameInterpolator_sV::Mode::Blend;
    case InterpolationType_Nearest:
        return FrameInterpolator_sV::Mode::Nearest;
    case InterpolationType_Fast:
        break;
    }
    return FrameInterpolator_sV::Mode::Fast;
}

/// Frames from the project's frame source, flow from Project_sV::requestFlow (edited flow first, spec 005)
class ProjectInput : public InterpolationInput_sV
{
public:
    ProjectInput(Project_sV *project, FrameSize size, const std::atomic<bool> *stop) :
        m_project(project), m_size(size), m_stop(stop) {}

    int framesCount() const override
    {
        return int(m_project->frameSource()->framesCount());
    }

    std::shared_ptr<const cv::Mat> frame(int n) override
    {
        return std::make_shared<const cv::Mat>(Interpolator_sV::toFloat(m_project->frameSource()->frameMat(n, m_size)));
    }

    std::shared_ptr<const cv::Mat> flow(int from, int to) override
    {
        if (m_stop != nullptr && *m_stop) {
            throw Error_sV(QObject::tr("Rendering stopped."));
        }
        std::shared_ptr<const FlowField_sV> field = m_project->requestFlow(from, to, m_size);
        if (!field) {
            throw Error_sV(QObject::tr("No optical flow is available from source frame %1 to %2; "
                                       "the frame cannot be interpolated.").arg(from).arg(to));
        }
        // FlowField_sV stores x and y interleaved, as CV_32FC2. The Mat refers to the field's data
        // and keeps the field alive.
        cv::Mat *mat = new cv::Mat(field->height(), field->width(), CV_32FC2,
                                   const_cast<FlowField_sV *>(field.get())->data());
        return std::shared_ptr<const cv::Mat>(mat, [field](const cv::Mat *m) { delete m; });
    }

private:
    Project_sV *m_project;
    FrameSize m_size;
    const std::atomic<bool> *m_stop;
};

}

cv::Mat Interpolator_sV::toMat(const QImage &image)
{
    const QImage rgb32 = image.convertToFormat(QImage::Format_RGB32);
    // Format_RGB32 is 0xffRRGGBB, i.e. B, G, R, 255 in memory on little-endian machines
    const cv::Mat bgra(rgb32.height(), rgb32.width(), CV_8UC4, const_cast<uchar *>(rgb32.constBits()),
                       size_t(rgb32.bytesPerLine()));
    cv::Mat bgr, result;
    cv::cvtColor(bgra, bgr, cv::COLOR_BGRA2BGR);
    bgr.convertTo(result, CV_32F, 1.0 / 255);
    return result;
}

QImage Interpolator_sV::toImage(const cv::Mat &mat)
{
    cv::Mat bgr8;
    mat.convertTo(bgr8, CV_8U, 255); // rounds and saturates
    QImage image(mat.cols, mat.rows, QImage::Format_RGB32);
    cv::Mat bgra(image.height(), image.width(), CV_8UC4, image.bits(), size_t(image.bytesPerLine()));
    cv::cvtColor(bgr8, bgra, cv::COLOR_BGR2BGRA);
    return image;
}

cv::Mat Interpolator_sV::interpolateMat(Project_sV *project, double frame, InterpolationType interpolation,
                                        FrameSize size, const std::atomic<bool> *stop) noexcept(false)
{
    ProjectInput input(project, size, stop);
    try {
        return FrameInterpolator_sV::create(mode(interpolation))->interpolate(input, frame);
    } catch (Error_sV &) {
        throw;
    } catch (InterpolationError_sV &err) {
        throw InterpolationError(QString::fromStdString(err.what()));
    } catch (std::exception &err) {
        throw Error_sV(QObject::tr("Interpolating source position %1 failed: %2").arg(frame).arg(err.what()));
    }
}

cv::Mat Interpolator_sV::toFloat(const cv::Mat &bgr16)
{
    CV_Assert(bgr16.type() == CV_16UC3);
    cv::Mat result;
    bgr16.convertTo(result, CV_32F, 1.0 / 65535);
    return result;
}

cv::Mat Interpolator_sV::to16(const cv::Mat &mat)
{
    cv::Mat result;
    mat.convertTo(result, CV_16U, 65535); // rounds and saturates
    return result;
}

cv::Mat Interpolator_sV::interpolate(Project_sV *project, float frame, const RenderPreferences_sV &prefs) noexcept(false)
{
    // On a source frame (within the core's tolerance): the decoded frame as it is
    const int nearest = qRound(frame);
    if (qAbs(frame - nearest) <= .001f && nearest >= 0 && nearest < int(project->frameSource()->framesCount())) {
        return project->frameSource()->frameMat(nearest, prefs.size);
    }
    return to16(interpolateMat(project, frame, prefs.interpolation, prefs.size, prefs.stop));
}
