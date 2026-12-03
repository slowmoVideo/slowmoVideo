/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef CACHEDIALOG_H
#define CACHEDIALOG_H

#include <QDialog>

class Project_sV;
class QLabel;

/// Project → Cache …: disk and memory use of the cache, and buttons to clear it (spec 005, 5b)
class CacheDialog : public QDialog
{
    Q_OBJECT
public:
    explicit CacheDialog(Project_sV *project, QWidget *parent = nullptr);

    /// "1.2 GB", "340 MB", …
    static QString formatBytes(qint64 bytes);

private slots:
    void slotUpdate();
    void slotClearProject();
    void slotClearAll();

private:
    Project_sV *m_project;
    QLabel *m_projectUsage;
    QLabel *m_sourceUsage;
    QLabel *m_totalUsage;
    QLabel *m_memoryUsage;

    /// Asks whether edited flow (\c bytes) should be deleted as well; false if cancelled
    bool askEditedFlow(qint64 bytes, bool *includingEditedFlow);
};

#endif // CACHEDIALOG_H
