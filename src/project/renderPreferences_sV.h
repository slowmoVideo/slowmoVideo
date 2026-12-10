#ifndef RENDERPREFERENCES_SV_H
#define RENDERPREFERENCES_SV_H

#include "../lib/defs_sV.hpp"

#include <atomic>

class RenderPreferences_sV
{
public:
    RenderPreferences_sV();

    InterpolationType interpolation;
    MotionblurType motionblur;
    FrameSize size;
    /// Render workers; 0: one per core (spec 006, 6b)
    int threads = 0;
    /// Set by the render task: when it becomes true, frames being rendered end early with an
    /// Error_sV instead of computing more optical flow (stopping within about one flow, 6b)
    const std::atomic<bool> *stop = nullptr;

    void setFps(Fps_sV fps);


    Fps_sV fps() const;

    bool fpsSetByUser() const;

private:
    Fps_sV m_fps;
    bool m_fpsSetByUser;
};

#endif // RENDERPREFERENCES_SV_H
