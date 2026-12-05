/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef DISKCACHE_SV_H
#define DISKCACHE_SV_H

#include <QtCore/QDir>
#include <QtCore/QString>

/**
  Disk tier of the cache (spec 005, batch 5b): a global budget for the cache root.

  Evictable entries are the folders \c sources/<fingerprint>/ (frame index and proxy) and
  \c projects/<id>/motionBlur/ (written before 6b, which renders motion blur in memory; still
  removed to free the space). Edited flow (\c projects/<id>/flow/) is never evicted.
  The least recently used entries go first; the open project's motion blur frames go last
  (oldest files first), and the open project's source is never evicted while it is open.
  Caches next to a project file (\c .sVcache) are chosen by the user and not counted.
  */
namespace DiskCache_sV
{
    /// Default 20 GiB (spec 005 Q3); stored in the preferences
    double budgetGiB();
    void setBudgetGiB(double gib);
    qint64 budget();

    /// Marks a cache folder as used now (file .last-used), for the eviction order
    void touch(const QDir &dir);

    /**
      Removes least-recently-used data until the cache root is within \c budget.
      \return Bytes removed
      */
    qint64 enforceBudget(const QString &keepProjectId, const QString &keepFingerprint, qint64 budget);
    /// enforceBudget() with the budget from the preferences
    qint64 enforceBudget(const QString &keepProjectId, const QString &keepFingerprint);

    /// Bytes of edited flow (\c flow/ folder) in a project cache folder
    qint64 editedFlowUsage(const QDir &projectDir);
    /**
      Removes a project's cached data (motion blur frames of older versions); with \c includingEditedFlow also
      its edited flow. The folder itself is removed if nothing is left.
      */
    void clearProject(const QDir &projectDir, bool includingEditedFlow);
    /**
      Clears the whole cache root. Edited flow of all projects is kept unless
      \c includingEditedFlow is set; the source \c keepFingerprint (in use) is kept.
      */
    void clearAll(bool includingEditedFlow, const QString &keepFingerprint = QString());
    /// Bytes of edited flow in the whole cache root
    qint64 editedFlowUsageAll();
}

#endif // DISKCACHE_SV_H
