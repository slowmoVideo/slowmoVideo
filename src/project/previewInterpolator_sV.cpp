/*
This file is part of slowmoVideo.

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "previewInterpolator_sV.h"
#include "abstractFrameSource_sV.h"
#include "interpolator_sV.h"
#include "../interpolation/frameInterpolator_sV.h"
#include "../lib/defs_sV.hpp"

#include <QtCore/QObject>
#include <map>
#include <opencv2/imgproc.hpp>
#include <opencv2/video/tracking.hpp>

class PreviewInterpolator_sV::Input : public InterpolationInput_sV
{
public:
    explicit Input(AbstractFrameSource_sV *source) :
        m_source(source),
        m_dis(cv::DISOpticalFlow::create(cv::DISOpticalFlow::PRESET_ULTRAFAST))
    {}

    int framesCount() const override
    {
        return int(m_source->framesCount());
    }

    std::shared_ptr<const cv::Mat> frame(int n) override
    {
        return entry(n).color;
    }

    std::shared_ptr<const cv::Mat> flow(int from, int to) override
    {
        const auto key = std::make_pair(from, to);
        auto it = m_flows.find(key);
        if (it != m_flows.end()) {
            return it->second;
        }
        auto result = std::make_shared<cv::Mat>();
        m_dis->calc(*entry(from).gray, *entry(to).gray, *result);
        // Keep the flows around the frames in use (playing forwards needs each pair once)
        while (m_flows.size() >= 4) {
            m_flows.erase(m_flows.begin());
        }
        m_flows[key] = result;
        return result;
    }

private:
    struct Entry {
        std::shared_ptr<const cv::Mat> color;
        std::shared_ptr<const cv::Mat> gray;
    };

    const Entry &entry(int n)
    {
        auto it = m_frames.find(n);
        if (it != m_frames.end()) {
            return it->second;
        }
        const QImage image = m_source->previewFrame(uint(n));
        if (image.isNull()) {
            throw Error_sV(QObject::tr("No preview of source frame %1.").arg(n));
        }
        auto color = std::make_shared<cv::Mat>(Interpolator_sV::toMat(image));
        cv::Mat gray8;
        {
            cv::Mat gray;
            cv::cvtColor(*color, gray, cv::COLOR_BGR2GRAY);
            gray.convertTo(gray8, CV_8U, 255);
        }
        while (m_frames.size() >= 4) {
            // Drop the frame farthest from the one requested
            auto farthest = std::abs(m_frames.begin()->first - n) > std::abs(m_frames.rbegin()->first - n)
                    ? m_frames.begin() : std::prev(m_frames.end());
            m_frames.erase(farthest);
        }
        return m_frames[n] = Entry{ color, std::make_shared<const cv::Mat>(gray8) };
    }

    AbstractFrameSource_sV *m_source;
    cv::Ptr<cv::DISOpticalFlow> m_dis;
    std::map<int, Entry> m_frames;
    std::map<std::pair<int, int>, std::shared_ptr<const cv::Mat>> m_flows;
};

PreviewInterpolator_sV::PreviewInterpolator_sV(AbstractFrameSource_sV *source) :
    m_input(new Input(source))
{
}

PreviewInterpolator_sV::~PreviewInterpolator_sV() = default;

QImage PreviewInterpolator_sV::frameAt(double position) noexcept(false)
{
    const int count = m_input->framesCount();
    if (count <= 0) {
        return QImage();
    }
    position = qBound(0.0, position, double(count - 1));
    try {
        static const std::unique_ptr<FrameInterpolator_sV> fast =
                FrameInterpolator_sV::create(FrameInterpolator_sV::Mode::Fast);
        return Interpolator_sV::toImage(fast->interpolate(*m_input, position));
    } catch (InterpolationError_sV &err) {
        throw Error_sV(QString::fromStdString(err.what()));
    } catch (cv::Exception &err) {
        throw Error_sV(QString::fromStdString(err.what()));
    }
}

int PreviewInterpolator_sV::nearestIndex(AbstractFrameSource_sV *source, double position)
{
    const int count = int(source->framesCount());
    return qBound(0, int(std::floor(position + .5)), qMax(0, count - 1));
}

QImage PreviewInterpolator_sV::nearestFrame(AbstractFrameSource_sV *source, double position)
{
    if (source->framesCount() <= 0) {
        return QImage();
    }
    return source->previewFrame(uint(nearestIndex(source, position)));
}
