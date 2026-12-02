#include "interpolator_sV.h"
#include "abstractFrameSource_sV.h"
#include "flowField_sV.h"
#include "../lib/interpolate_sV.h"
#include <QtCore/QObject>

#define MIN_FRAME_DIST .001

namespace {
/// Ends the render with an error instead of crashing when no optical flow could be built.
void requireFlow(const FlowField_sV *flow, float frame)
{
    if (flow == NULL) {
        throw Error_sV(QObject::tr("No optical flow is available for source frame %1; "
                                   "the frame cannot be interpolated.").arg(frame));
    }
}
}

QImage Interpolator_sV::interpolate(Project_sV *pr, float frame, const RenderPreferences_sV &prefs) noexcept(false)
{
    if (frame > pr->frameSource()->framesCount()) {
        throw InterpolationError(QObject::tr("Requested frame %1: Not within valid range. (%2 frames)")
                                 .arg(frame).arg(pr->frameSource()->framesCount()));
    }
    // A position within MIN_FRAME_DIST of a whole frame (on either side, e.g. 14.99999
    // from rounding) is that frame. Interpolating it would compute flow for nothing.
    if (qAbs(frame - qRound(frame)) > MIN_FRAME_DIST) {
        
        QImage left = pr->frameSource()->frameAt(floor(frame), prefs.size);
        QImage right = pr->frameSource()->frameAt(floor(frame)+1, prefs.size);
        QImage out(left.size(), QImage::Format_ARGB32);
        
        /// Position between two frames, on [0 1]
        const float pos = frame-floor(frame);
        
        switch (prefs.interpolation) {
            case InterpolationType_Twoway: {
                FlowField_sV *forwardFlow = pr->requestFlow(floor(frame), floor(frame)+1, prefs.size);
                FlowField_sV *backwardFlow = pr->requestFlow(floor(frame)+1, floor(frame), prefs.size);
                requireFlow(forwardFlow, frame);
                requireFlow(backwardFlow, frame);
                
                Interpolate_sV::twowayFlow(left, right, forwardFlow, backwardFlow, pos, out);
                delete forwardFlow;
                delete backwardFlow;
                
            }
                break;
            case InterpolationType_TwowayNew: {
                FlowField_sV *forwardFlow = pr->requestFlow(floor(frame), floor(frame)+1, prefs.size);
                FlowField_sV *backwardFlow = pr->requestFlow(floor(frame)+1, floor(frame), prefs.size);
                requireFlow(forwardFlow, frame);
                requireFlow(backwardFlow, frame);
                
                Interpolate_sV::newTwowayFlow(left, right, forwardFlow, backwardFlow, pos, out);
                delete forwardFlow;
                delete backwardFlow;
                
            }
                break;
            case InterpolationType_Forward: {
                FlowField_sV *forwardFlow = pr->requestFlow(floor(frame), floor(frame)+1, prefs.size);
                requireFlow(forwardFlow, frame);
                
                Interpolate_sV::forwardFlow(left, forwardFlow, pos, out);
                delete forwardFlow;
                
            }
                break;
            case InterpolationType_ForwardNew: {
                FlowField_sV *forwardFlow = pr->requestFlow(floor(frame), floor(frame)+1, prefs.size);
                requireFlow(forwardFlow, frame);
                
                Interpolate_sV::newForwardFlow(left, forwardFlow, pos, out);
                delete forwardFlow;
                
            }
                break;
            case InterpolationType_Bezier: {
                FlowField_sV *currNext = NULL; // Allowed to be NULL (e.g. at the last frame)
                if (floor(frame)+2 < pr->frameSource()->framesCount()) {
                    currNext = pr->requestFlow(floor(frame)+2, floor(frame)+1, prefs.size);
                }
                FlowField_sV *currPrev = pr->requestFlow(floor(frame)+0, floor(frame)+1, prefs.size);
                
                if (currPrev == NULL) {
                    delete currNext;
                }
                requireFlow(currPrev, frame);
                
                Interpolate_sV::bezierFlow(left, right, currPrev, currNext, pos, out);
                
                delete currNext;
                delete currPrev;
                
            }
                break;
            case InterpolationType_None: {
                //qDebug() << "Simple interpolation type!";
                Interpolate_sV::simpleinterpolate(left, right, pos, out);
            }
                break;
            case InterpolationType_Nearest: {
                Interpolate_sV::nearestinterpolate(left, right, pos, out);
            }
                break;
            default : {
                throw Error_sV(QObject::tr("Unsupported interpolation type %1.").arg(prefs.interpolation));
            }
        }
        return out;
    } else {
        qDebug() << "No interpolation necessary.";
        return pr->frameSource()->frameAt(qRound(frame), prefs.size);
    }
}
