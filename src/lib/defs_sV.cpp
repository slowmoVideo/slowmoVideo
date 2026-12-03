#include "defs_sV.hpp"

#include <QtCore/QObject>
#include <QtCore/QRegularExpression>

Error_sV::Error_sV(QString msg) :
    m_message(msg)
{
    qDebug() << msg;
}

QString Error_sV::message() const {
    return m_message;
}

FlowBuildingError::FlowBuildingError(QString msg) :
    Error_sV(msg)
{
    qDebug() << "Flow building error: " << msg;
}
FrameSourceError::FrameSourceError(QString msg) :
    Error_sV(msg)
{
    qDebug() << "Frame source error: " << msg;
}
InterpolationError::InterpolationError(QString msg) :
    Error_sV(msg)
{
    qDebug() << "Interpolation error : " << msg;
}

QString toString(const QSize &size)
{
    return QString::fromUtf8("%1×%2").arg(size.width()).arg(size.height());
}

QString toString(const FrameSize &size)
{
    switch (size) {
    case FrameSize_Orig:
        return QObject::tr("Orig");
    case FrameSize_Small:
        return QObject::tr("Small");
    default:
        Q_ASSERT(false);
        return QObject::tr("Unknown size");
    }
}

QString toString(const FlowDirection &dir)
{
    switch (dir) {
    case FlowDirection_Forward:
        return QObject::tr("Forward");
    case FlowDirection_Backward:
        return QObject::tr("Backward");
    default:
        Q_ASSERT(false);
        return QObject::tr("Unknown direction");
    }
}

QString toString(const CurveType &curveType)
{
    switch (curveType) {
    case CurveType_Linear:
        return QObject::tr("Linear");
    case CurveType_Bezier:
        return QObject::tr("Bézier");
    default:
        Q_ASSERT(false);
        return QObject::tr("Unknown curve type");
    }
}

QString toString(const QPointF &p)
{
    return QString("(%1|%2)").arg(p.x()).arg(p.y());
}

QString toString(const TagAxis axis)
{
    switch (axis) {
    case TagAxis_Source:
        return QObject::tr("Source axis");
    case TagAxis_Output:
        return QObject::tr("Output axis");
    default:
        Q_ASSERT(false);
        return QObject::tr("Unknown axis");
    }
}

QString toString(const InterpolationType &interpolation)
{
    switch (interpolation) {
    case InterpolationType_Fast:
        return QObject::tr("Fast (optical flow)");
    case InterpolationType_Blend:
        return QObject::tr("Blend");
    case InterpolationType_Nearest:
        return QObject::tr("Nearest frame");
    }
    return QObject::tr("Unknown interpolation");
}

QString interpolationName(InterpolationType interpolation)
{
    switch (interpolation) {
    case InterpolationType_Fast:
        return "fast";
    case InterpolationType_Blend:
        return "blend";
    case InterpolationType_Nearest:
        return "nearest";
    }
    return "fast";
}

InterpolationType interpolationFromName(const QString &name, bool *ok)
{
    if (ok != nullptr) {
        *ok = true;
    }
    for (InterpolationType type : { InterpolationType_Fast, InterpolationType_Blend, InterpolationType_Nearest }) {
        if (name == interpolationName(type)) {
            return type;
        }
    }
    if (ok != nullptr) {
        *ok = false;
    }
    return InterpolationType_Fast;
}

InterpolationType interpolationFromLegacy(int type)
{
    switch (type) {
    case 30:
        return InterpolationType_Blend;
    case 40:
        return InterpolationType_Nearest;
    default:
        return InterpolationType_Fast;
    }
}

QString toString(const MotionblurType &type)
{
    switch (type) {
    case MotionblurType_Stacking:
        return QObject::tr("Stacking");
    case MotionblurType_Convolving:
        return QObject::tr("Convolution");
    case MotionblurType_Nearest:
        return QObject::tr("Nearest (no blurring)");
    default:
        Q_ASSERT(false);
        return QString("Unknown motion blur type");
    }
}

Fps_sV::Fps_sV(int num, int den) noexcept(false) :
    num(num), den(den)
{
    if (den <= 0) {
        throw Error_sV("FPS denominator must be >= 0.");
    }
}
Fps_sV::Fps_sV(QString fpsString) noexcept(false)
{
    static const QRegularExpression e(QRegularExpression::anchoredPattern("(\\d+)\\/(\\d+)"));
    const QRegularExpressionMatch m = e.match(fpsString);
    if (m.hasMatch()) {
        num = m.captured(1).toInt();
        den = m.captured(2).toInt();
        if (den <= 0) {
            throw Error_sV("FPS denominator must be >= 0.");
        }
    } else {
        throw Error_sV("Cannot create fps value from " + fpsString);
    }
}
Fps_sV::Fps_sV(float fps) noexcept(false)
{
    if (fps <= 0) {
        throw Error_sV(QString("FPS value must be larger than zero (is: %1)").arg(fps));
    }
    // Check for 23.976 and similar numbers (24*1000/1001)
    if (fabs(1000*ceil(fps)-1001*fps) < 7) {
        num = 1000*ceil(fps);
        den = 1001;
    } else {
        num = 100000*fps;
        den = 100000;
        // Prettify
        for (int i = 10; i > 1; i--) {
            while (num % i == 0 && den % i == 0) {
                num /= i;
                den /= i;
            }
        }
    }
}

QString Fps_sV::toString() const
{
    return QString("%1/%2").arg(num).arg(den);
}
