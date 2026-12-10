/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef SHUTTERFUNCTION_SV_H
#define SHUTTERFUNCTION_SV_H

#include <QtCore/QString>
#include <QtCore/QPointF>
#include <QtQml/QJSValue>
class QJSEngine;

/**
  \brief Defines the shutter length over a node segment.

  The function is written in JavaScript (ECMAScript) and evaluated with QJSEngine.
  Examples:

  \code
  // 180° shutter
  return 1/2*dy;
  \endcode

  \code
  // (replay speed)²
  return Math.pow(dy/dx, 2);
  \endcode

  \code
  // Variable declarations
  var dx = 1/fps;
  var speed = dy/dx;
  if (speed < 1) { speed = 0; }
  return speed;
  \endcode
*/
class ShutterFunction_sV
{
public:
    /// Creates a default shutter function (evaluates to 0)
    ShutterFunction_sV();
    /// Creates a shutter function from the given JavaScript code
    ShutterFunction_sV(const QString& function);
    /// Copy constructor
    ShutterFunction_sV(const ShutterFunction_sV& other);
    /// Destructor
    ~ShutterFunction_sV();

    /// Default template header with some comments and the available variables
    static QString templateHeader;
    /// Example body,
    static QString templateBody;
    /// Default template footer
    static QString templateFooter;

    /// Does not do any checking/validating of the ID.
    void setID(const QString id);
    /// Compiles the given function code
    void updateFunction(const QString& function);

    /// Function's ID (empty by default)
    QString id() const;
    /// Code used by this function
    QString function() const;
    /// True for the trail preset (spec 003, B13): older moments of the exposure fade out
    bool fadesOut() const { return m_fadesOut; }
    /**
      Evaluates the function with the given parameters. The returned value is
      the desired shutter duration in seconds.
      \param x x location between two nodes, scaled to <pre>[0,1]</pre>
      \param t Output time
      \param fps Output frames per second
      \param y Source frame at position x
      \param dy Source time (seconds) to the next output frame
      \return Shutter length; multiplied by \c fps it is the blur length in source frames
      */
    float evaluate(const float x, const float t, const float fps, const float y, const float dy);

private:
    QString m_id;
    QString m_function;
    bool m_fadesOut = false;

    QJSEngine *m_scriptEngine;
    QJSValue m_compiledFunction;

    void init();
    void operator =(const ShutterFunction_sV &other);
};

#endif // SHUTTERFUNCTION_SV_H
