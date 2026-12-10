/*
This file is part of slowmoVideo.

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef SHUTTERPRESET_SV_H
#define SHUTTERPRESET_SV_H

#include <QtCore/QCoreApplication>
#include <QtCore/QList>
#include <QtCore/QString>
#include <QtCore/QVector>

/**
  \brief Shutter function presets (spec 003, B13)

  A preset is stored in the project as an ordinary shutter function (JavaScript), so that
  older versions and the function editor keep working. Its first line names the preset:

  \code
  // slowmoVideo preset: film180
  \endcode

  The shutter length is written in source frames: the value returned by a shutter function is
  multiplied by the render frame rate (\c fps) to get the blur length in source frames, so a
  full frame interval is <tt>dy * sourceFps / fps</tt>. The source frame rate is written into
  the code when the preset is added to a project.

  The \e weights describe how much each moment of the exposure contributes, as a function of the
  position s in the exposure: s = 0 is the output frame's own time (the oldest sample), s = 1 the
  end of the exposure (the newest sample). Only the trail preset has non-uniform weights; old
  versions render it with uniform weights.
  */
class ShutterPreset_sV
{
    Q_DECLARE_TR_FUNCTIONS(ShutterPreset_sV)
public:
    enum Preset {
        Off,       ///< No motion blur
        Film180,   ///< Shutter open for half the frame interval
        Long360,   ///< Shutter open for the whole frame interval
        Trail,     ///< Two frame intervals, older moments fade out
        Custom     ///< Any other shutter function
    };

    /// The presets shown in the dialog, without Custom
    static QList<Preset> presets();
    /// ID of the shutter function in the project, e.g. "film180"; empty for Off and Custom
    static QString key(Preset preset);
    /// Display name, e.g. "Film look (180° shutter)"
    static QString name(Preset preset);
    /// One sentence on what it looks like and when to use it
    static QString description(Preset preset);
    /// Exposure length in frame intervals (0.5 for 180°)
    static double length(Preset preset);
    /// JavaScript body of the shutter function for a source with the given frame rate
    static QString code(Preset preset, double sourceFps);
    /// The preset named in the first line of \c code, or Custom
    static Preset fromCode(const QString &code);

    /**
      Weight of the moment at position s in [0,1] of the exposure (0: oldest, the output frame's
      own time; 1: newest). Uniform presets return 1.
      */
    static float weight(Preset preset, float s);
    /**
      Weights of \c samples moments spread evenly over \c intervals frame intervals, starting at
      the output frame's time; 0 where the shutter is closed. For the plot and the unit tests.
      */
    static QVector<float> weightsOverInterval(Preset preset, int samples, double intervals = 1);

    /// Marker in the first line of a preset's code
    static const QString marker;
};

#endif // SHUTTERPRESET_SV_H
