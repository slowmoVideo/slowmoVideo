#include "testRecentProjects_sV.h"

#include "../project/recentProjects_sV.h"

#include <QSettings>
#include <QTemporaryDir>

void TestRecentProjects_sV::slotTestOrder()
{
    // Spec 007, H6: newest first; opening an entry again moves it to the top, no duplicates
    QTemporaryDir dir;
    QSettings settings(dir.filePath("s.ini"), QSettings::IniFormat);
    RecentProjects_sV recent(settings);
    QVERIFY(recent.list().isEmpty());
    recent.add("/p/a.sVproj");
    recent.add("/p/b.sVproj");
    recent.add("/p/c.sVproj");
    QCOMPARE(recent.list(), QStringList({"/p/c.sVproj", "/p/b.sVproj", "/p/a.sVproj"}));
    recent.add("/p/b.sVproj");
    QCOMPARE(recent.list(), QStringList({"/p/b.sVproj", "/p/c.sVproj", "/p/a.sVproj"}));
    recent.add("");
    QCOMPARE(recent.list().size(), 3);
}

void TestRecentProjects_sV::slotTestLimit()
{
    QTemporaryDir dir;
    QSettings settings(dir.filePath("s.ini"), QSettings::IniFormat);
    RecentProjects_sV recent(settings);
    for (int i = 0; i < 15; i++) {
        recent.add(QString("/p/%1.sVproj").arg(i));
    }
    QCOMPARE(recent.list().size(), RecentProjects_sV::maxEntries());
    QCOMPARE(RecentProjects_sV::maxEntries(), 10);
    QCOMPARE(recent.list().first(), QString("/p/14.sVproj"));
    QCOMPARE(recent.list().last(), QString("/p/5.sVproj"));
    // A hand-edited, longer list is cut too
    settings.setValue("recentProjects", QStringList(20, "/x.sVproj") << "/y.sVproj");
    QCOMPARE(recent.list(), QStringList({"/x.sVproj", "/y.sVproj"}));
}

void TestRecentProjects_sV::slotTestCleanedPaths()
{
    QTemporaryDir dir;
    QSettings settings(dir.filePath("s.ini"), QSettings::IniFormat);
    RecentProjects_sV recent(settings);
    recent.add("/p/sub/../a.sVproj");
    recent.add("/p/./a.sVproj");
    recent.add("/p//a.sVproj");
    QCOMPARE(recent.list(), QStringList({"/p/a.sVproj"}));
    // Relative paths become absolute
    const QString relative = "rel.sVproj";
    recent.add(relative);
    QCOMPARE(recent.list().first(), QDir::cleanPath(QDir::current().absoluteFilePath(relative)));
    QVERIFY(QDir::isAbsolutePath(recent.list().first()));
}

void TestRecentProjects_sV::slotTestRemoveAndClear()
{
    QTemporaryDir dir;
    QSettings settings(dir.filePath("s.ini"), QSettings::IniFormat);
    RecentProjects_sV recent(settings);
    recent.add("/p/a.sVproj");
    recent.add("/p/b.sVproj");
    recent.remove("/p/x/../a.sVproj");
    QCOMPARE(recent.list(), QStringList({"/p/b.sVproj"}));
    recent.clear();
    QVERIFY(recent.list().isEmpty());
}

void TestRecentProjects_sV::slotTestStored()
{
    // The list survives a restart (a new settings object on the same file)
    QTemporaryDir dir;
    {
        QSettings settings(dir.filePath("s.ini"), QSettings::IniFormat);
        RecentProjects_sV recent(settings);
        recent.add("/p/a.sVproj");
        recent.add("/p/b.sVproj");
    }
    QSettings settings(dir.filePath("s.ini"), QSettings::IniFormat);
    QCOMPARE(RecentProjects_sV(settings).list(), QStringList({"/p/b.sVproj", "/p/a.sVproj"}));
}
