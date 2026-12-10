/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef RECENTPROJECTS_SV_H
#define RECENTPROJECTS_SV_H

#include <QString>
#include <QStringList>

class QSettings;

/**
  \brief The list for File → Open Recent (spec 007, H6)

  The last maxEntries() project files, newest first, stored in the application settings
  (key \c recentProjects), not in a project. Paths are absolute and cleaned; a path is in the
  list once.
  */
class RecentProjects_sV
{
public:
    explicit RecentProjects_sV(QSettings &settings);

    static int maxEntries() { return 10; }
    /// Absolute, cleaned path (\c ./ and \c ../ resolved, no trailing separator)
    static QString cleaned(const QString &path);

    QStringList list() const;
    /// Puts \c path at the top (after opening or saving it)
    void add(const QString &path);
    void remove(const QString &path);
    void clear();

private:
    QSettings &m_settings;
    void store(const QStringList &list);
};

#endif // RECENTPROJECTS_SV_H
