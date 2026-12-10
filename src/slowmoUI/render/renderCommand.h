/*
This file is part of slowmoVideo.
Copyright (C) 2011  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef RENDERCOMMAND_H
#define RENDERCOMMAND_H

#include <QtCore/QStringList>

/**
  \brief `slowmoVideo render`: renders a project from the command line.

  The project is prepared as the GUI prepares it when it opens it (frame extraction
  included), and the render task is built from the render settings stored in the
  project (RenderTask_sV::fromProjectPreferences()). Options override those settings.
  Needs a QCoreApplication; does not need a display.
  */
namespace RenderCommand
{
/// \param arguments Program name, then the arguments after `render`
/// \return Exit code: 0 on success, 1 on errors, 2 on invalid arguments
int run(const QStringList &arguments);
}

#endif // RENDERCOMMAND_H
