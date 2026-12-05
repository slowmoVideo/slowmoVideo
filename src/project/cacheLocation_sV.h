/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef CACHELOCATION_SV_H
#define CACHELOCATION_SV_H

#include <QtCore/QDir>
#include <QtCore/QString>
#include <QtCore/QStringList>

/**
  \brief Where cached data lives (spec 005, batch 5a).

  Two tiers under the cache root (\c $XDG_CACHE_HOME/slowmoVideo):
  \li \c sources/<fingerprint>/ for data that depends only on the source (frames, later
      proxies and frame indexes). Projects on the same source share it.
  \li \c projects/<projectId>/ for data that depends on the project (flow, edited
      flow; motion blur frames of versions before 006 6b). Optionally next to the project file instead,
      in \c <name>.sVcache/.

  Directories are not created here; code that writes a file creates its directory.
  */
class CacheLocation_sV
{
public:
    /// \c $XDG_CACHE_HOME/slowmoVideo (e.g. ~/.cache/slowmoVideo)
    static QString root();

    /**
      Fingerprint of a source: size and modification time of each file, and a hash of the
      first and last MiB of the first and last file. For image sequences, the file names
      (not their folder) are included as well, since they define the order.
      The path of the source is not part of it, so moving a source keeps its cache.
      */
    static QString sourceFingerprint(const QStringList &files);

    /**
      Project ID for a project file without one (written by older versions): SHA-1 of the
      absolute path, 24 hex digits. It stays the same until the file is saved with an ID, so
      repeated renders of an unsaved old project use the same cache folder.
      */
    static QString pathProjectId(const QString &projectFilename);

    /// Source tier, e.g. sources/<fingerprint>/frames/small
    static QDir sourceDir(const QString &fingerprint, const QString &subdir = QString());

    /**
      Project tier: \c projects/<projectId>/ in the cache root, or \c <name>.sVcache/ next to
      the project file if \c nextToProject is set and the project has a file name.
      */
    static QDir projectDir(const QString &projectId, const QString &projectFilename, bool nextToProject,
                           const QString &subdir = QString());

    /// Folders from slowmoVideo ≤ 0.6 in the project folder: frames, cache, rendered
    static QStringList oldCacheFolderNames();

    /// Bytes used by all files below \c path
    static qint64 diskUsage(const QString &path);

    /// Copies the folder \c from with its content to \c to (which may exist already).
    static bool copyRecursively(const QString &from, const QString &to);
    /// Moves the folder \c from to \c to (rename if possible, otherwise copy and delete).
    static bool moveRecursively(const QString &from, const QString &to);
};

#endif // CACHELOCATION_SV_H
