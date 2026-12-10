/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "diskCache_sV.h"
#include "cacheLocation_sV.h"

#include <QtCore/QDateTime>
#include <QtCore/QDebug>
#include <QtCore/QDirIterator>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QSettings>

#include <algorithm>

namespace {

const int DefaultBudgetGiB = 20;
const char *LastUsed = ".last-used";

QDateTime lastUsed(const QString &dir)
{
    const QFileInfo marker(QDir(dir).absoluteFilePath(LastUsed));
    return marker.exists() ? marker.lastModified() : QFileInfo(dir).lastModified();
}

struct Entry {
    QString path;
    qint64 bytes;
    QDateTime used;
    bool current;
};

QList<Entry> entries(const QString &keepProjectId, const QString &keepFingerprint)
{
    QList<Entry> list;
    const QDir sources(CacheLocation_sV::root() + "/sources");
    for (const QFileInfo &dir : sources.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (!keepFingerprint.isEmpty() && dir.fileName() == keepFingerprint) {
            continue; // in use
        }
        list << Entry{dir.absoluteFilePath(), CacheLocation_sV::diskUsage(dir.absoluteFilePath()),
                      lastUsed(dir.absoluteFilePath()), false};
    }
    const QDir projects(CacheLocation_sV::root() + "/projects");
    for (const QFileInfo &dir : projects.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString motionBlur = QDir(dir.absoluteFilePath()).absoluteFilePath("motionBlur");
        if (!QFileInfo::exists(motionBlur)) {
            continue;
        }
        list << Entry{motionBlur, CacheLocation_sV::diskUsage(motionBlur), lastUsed(dir.absoluteFilePath()),
                      dir.fileName() == keepProjectId};
    }
    // Others before the current project, then least recently used first
    std::sort(list.begin(), list.end(), [](const Entry &a, const Entry &b) {
        if (a.current != b.current) {
            return !a.current;
        }
        return a.used < b.used;
    });
    return list;
}

/// Removes files below \c dir, oldest first, until \c bytes are freed
qint64 removeOldestFiles(const QString &dir, qint64 bytes)
{
    QList<QFileInfo> files;
    QDirIterator it(dir, QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        files << it.fileInfo();
    }
    std::sort(files.begin(), files.end(), [](const QFileInfo &a, const QFileInfo &b) {
        return a.lastModified() < b.lastModified();
    });
    qint64 removed = 0;
    for (const QFileInfo &file : files) {
        if (removed >= bytes) {
            break;
        }
        if (QFile::remove(file.absoluteFilePath())) {
            removed += file.size();
        }
    }
    return removed;
}

/// Removes everything in \c dir except the names in \c keepNames ("a|b")
void removeExcept(const QString &dir, const QString &keepNames)
{
    const QStringList keep = keepNames.split('|');
    for (const QFileInfo &entry : QDir(dir).entryInfoList(QDir::Files | QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot)) {
        if (keep.contains(entry.fileName())) {
            continue;
        }
        if (entry.isDir() && !entry.isSymLink()) {
            QDir(entry.absoluteFilePath()).removeRecursively();
        } else {
            QFile::remove(entry.absoluteFilePath());
        }
    }
}

}

double DiskCache_sV::budgetGiB()
{
    return qMax(1.0, QSettings().value("cache/diskBudgetGiB", DefaultBudgetGiB).toDouble());
}

void DiskCache_sV::setBudgetGiB(double gib)
{
    QSettings().setValue("cache/diskBudgetGiB", qMax(1.0, gib));
}

qint64 DiskCache_sV::budget()
{
    return qint64(budgetGiB() * (qint64(1) << 30));
}

void DiskCache_sV::touch(const QDir &dir)
{
    if (!dir.exists()) {
        return;
    }
    QFile marker(dir.absoluteFilePath(LastUsed));
    if (marker.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        marker.write(QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toUtf8() + "\n");
    }
}

qint64 DiskCache_sV::enforceBudget(const QString &keepProjectId, const QString &keepFingerprint)
{
    return enforceBudget(keepProjectId, keepFingerprint, budget());
}

qint64 DiskCache_sV::enforceBudget(const QString &keepProjectId, const QString &keepFingerprint, qint64 budget)
{
    qint64 used = CacheLocation_sV::diskUsage(CacheLocation_sV::root());
    if (used <= budget) {
        return 0;
    }
    qint64 removed = 0;
    for (const Entry &entry : entries(keepProjectId, keepFingerprint)) {
        if (used - removed <= budget) {
            break;
        }
        if (entry.current) {
            // The open project: only as many of its oldest motion blur frames as needed
            removed += removeOldestFiles(entry.path, used - removed - budget);
        } else if (QDir(entry.path).removeRecursively()) {
            qDebug() << "Cache budget: removed" << entry.path << entry.bytes / (1 << 20) << "MiB";
            removed += entry.bytes;
        }
    }
    if (used - removed > budget) {
        qWarning() << "The cache needs" << (used - removed) / (1 << 20) << "MiB, more than its budget of"
                   << budget / (1 << 20) << "MiB (edited flow and the open source are kept).";
    }
    return removed;
}

qint64 DiskCache_sV::editedFlowUsage(const QDir &projectDir)
{
    return CacheLocation_sV::diskUsage(projectDir.absoluteFilePath("flow"));
}

void DiskCache_sV::clearProject(const QDir &projectDir, bool includingEditedFlow)
{
    if (!projectDir.exists()) {
        return;
    }
    if (includingEditedFlow) {
        QDir(projectDir).removeRecursively();
    } else {
        removeExcept(projectDir.absolutePath(), "flow");
        if (QDir(projectDir).isEmpty()) {
            QDir().rmdir(projectDir.absolutePath());
        }
    }
}

void DiskCache_sV::clearAll(bool includingEditedFlow, const QString &keepFingerprint)
{
    const QString root = CacheLocation_sV::root();
    removeExcept(root, "sources|projects");
    const QDir sources(root + "/sources");
    for (const QFileInfo &dir : sources.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (dir.fileName() != keepFingerprint || keepFingerprint.isEmpty()) {
            QDir(dir.absoluteFilePath()).removeRecursively();
        }
    }
    const QDir projects(root + "/projects");
    for (const QFileInfo &dir : projects.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        clearProject(QDir(dir.absoluteFilePath()), includingEditedFlow);
    }
}

qint64 DiskCache_sV::editedFlowUsageAll()
{
    qint64 bytes = 0;
    const QDir projects(CacheLocation_sV::root() + "/projects");
    for (const QFileInfo &dir : projects.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        bytes += editedFlowUsage(QDir(dir.absoluteFilePath()));
    }
    return bytes;
}
