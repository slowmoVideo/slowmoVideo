/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "recentProjects_sV.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>

namespace {
const char *Key = "recentProjects";
}

RecentProjects_sV::RecentProjects_sV(QSettings &settings) :
    m_settings(settings)
{
}

QString RecentProjects_sV::cleaned(const QString &path)
{
    if (path.isEmpty()) {
        return QString();
    }
    return QDir::cleanPath(QFileInfo(path).absoluteFilePath());
}

QStringList RecentProjects_sV::list() const
{
    QStringList result;
    for (const QString &entry : m_settings.value(Key).toStringList()) {
        const QString path = cleaned(entry);
        if (!path.isEmpty() && !result.contains(path)) {
            result << path;
        }
    }
    return result.mid(0, maxEntries());
}

void RecentProjects_sV::add(const QString &path)
{
    const QString clean = cleaned(path);
    if (clean.isEmpty()) {
        return;
    }
    QStringList entries = list();
    entries.removeAll(clean);
    entries.prepend(clean);
    store(entries.mid(0, maxEntries()));
}

void RecentProjects_sV::remove(const QString &path)
{
    QStringList entries = list();
    entries.removeAll(cleaned(path));
    store(entries);
}

void RecentProjects_sV::clear()
{
    store(QStringList());
}

void RecentProjects_sV::store(const QStringList &list)
{
    if (list.isEmpty()) {
        m_settings.remove(Key);
    } else {
        m_settings.setValue(Key, list);
    }
}
