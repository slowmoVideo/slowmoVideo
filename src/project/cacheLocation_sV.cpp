/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "cacheLocation_sV.h"

#include <QtCore/QCryptographicHash>
#include <QtCore/QDateTime>
#include <QtCore/QDirIterator>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QStandardPaths>

namespace {
const qint64 MiB = 1024 * 1024;

void addFileEnds(QCryptographicHash &hash, const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    hash.addData(file.read(MiB));
    if (file.size() > MiB) {
        file.seek(qMax(MiB, file.size() - MiB));
        hash.addData(file.read(MiB));
    }
}
}

QString CacheLocation_sV::root()
{
    // Not CacheLocation: that one depends on the application and organisation name.
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + "/slowmoVideo";
}

QString CacheLocation_sV::sourceFingerprint(const QStringList &files)
{
    if (files.isEmpty()) {
        return QString();
    }
    QCryptographicHash hash(QCryptographicHash::Sha1);
    for (const QString &file : files) {
        const QFileInfo info(file);
        if (files.size() > 1) {
            hash.addData(info.fileName().toUtf8());
        }
        hash.addData(QByteArray::number(info.size()));
        hash.addData(QByteArray::number(info.lastModified().toMSecsSinceEpoch()));
    }
    addFileEnds(hash, files.first());
    if (files.size() > 1) {
        addFileEnds(hash, files.last());
    }
    return QString::fromLatin1(hash.result().toHex().left(24));
}

QString CacheLocation_sV::pathProjectId(const QString &projectFilename)
{
    const QString path = QDir::cleanPath(QFileInfo(projectFilename).absoluteFilePath());
    return QString::fromLatin1(QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha1).toHex().left(24));
}

QDir CacheLocation_sV::sourceDir(const QString &fingerprint, const QString &subdir)
{
    QString path = root() + "/sources/" + (fingerprint.isEmpty() ? QString("none") : fingerprint);
    if (!subdir.isEmpty()) {
        path += "/" + subdir;
    }
    return QDir(path);
}

QDir CacheLocation_sV::projectDir(const QString &projectId, const QString &projectFilename, bool nextToProject,
                                  const QString &subdir)
{
    QString path;
    if (nextToProject && !projectFilename.isEmpty()) {
        const QFileInfo info(projectFilename);
        path = info.absoluteDir().absoluteFilePath(info.completeBaseName() + ".sVcache");
    } else {
        path = root() + "/projects/" + projectId;
    }
    if (!subdir.isEmpty()) {
        path += "/" + subdir;
    }
    return QDir(path);
}

QStringList CacheLocation_sV::oldCacheFolderNames()
{
    return QStringList() << "frames" << "cache" << "rendered";
}

qint64 CacheLocation_sV::diskUsage(const QString &path)
{
    qint64 bytes = 0;
    QDirIterator it(path, QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        bytes += it.fileInfo().size();
    }
    return bytes;
}

bool CacheLocation_sV::copyRecursively(const QString &from, const QString &to)
{
    const QDir source(from);
    if (!source.exists()) {
        return false;
    }
    if (!QDir().mkpath(to)) {
        return false;
    }
    bool ok = true;
    const QFileInfoList entries = source.entryInfoList(QDir::Files | QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot);
    for (const QFileInfo &entry : entries) {
        const QString target = QDir(to).absoluteFilePath(entry.fileName());
        if (entry.isDir() && !entry.isSymLink()) {
            ok &= copyRecursively(entry.absoluteFilePath(), target);
        } else {
            QFile::remove(target);
            ok &= QFile::copy(entry.absoluteFilePath(), target);
        }
    }
    return ok;
}

bool CacheLocation_sV::moveRecursively(const QString &from, const QString &to)
{
    if (!QDir(from).exists()) {
        return false;
    }
    if (!QFileInfo::exists(to)) {
        QDir().mkpath(QFileInfo(to).absolutePath());
        if (QDir().rename(from, to)) {
            return true;
        }
    }
    // Other file system, or the target exists already
    if (!copyRecursively(from, to)) {
        return false;
    }
    return QDir(from).removeRecursively();
}
