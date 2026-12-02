#include "testAvconvInfo_sV.h"

#include "lib/avconvInfo_sV.h"

#include <QtTest/QtTest>
#include <QCoreApplication>
#include <QFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>

namespace {

QString pathFfmpeg()
{
    QString found = QStandardPaths::findExecutable("ffmpeg");
    if (found.isEmpty()) {
        found = QStandardPaths::findExecutable("avconv");
    }
    return found.isEmpty() ? QString("ffmpeg") : found;
}

void writeExecutable(const QString &path)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("#!/bin/sh\necho ffmpeg version test\n");
    f.close();
    QVERIFY(f.setPermissions(f.permissions() | QFileDevice::ExeOwner | QFileDevice::ExeUser));
}

}

void TestAvconvInfo_sV::initTestCase()
{
    // Keep the user's real settings untouched
    QStandardPaths::setTestModeEnabled(true);
    QVERIFY(QCoreApplication::instance() != nullptr);
    QVERIFY(AvconvInfo::bundledExecutable().isEmpty());
}

void TestAvconvInfo_sV::cleanup()
{
    QSettings().remove("binaries/ffmpeg");
    QFile::remove(QCoreApplication::applicationDirPath() + "/ffmpeg");
}

void TestAvconvInfo_sV::testAutomatic()
{
    QCOMPARE(AvconvInfo::ffmpegExecutable(), pathFfmpeg());
}

void TestAvconvInfo_sV::testOldDefaultIsAutomatic()
{
    // v0.6 and the first Qt 6 builds stored "ffmpeg" automatically; that is not a user choice.
    QSettings().setValue("binaries/ffmpeg", "ffmpeg");
    QCOMPARE(AvconvInfo::ffmpegExecutable(), pathFfmpeg());
}

void TestAvconvInfo_sV::testMissingConfiguredFallsBack()
{
    // e.g. a path inside the mount point of an earlier AppImage run
    QSettings().setValue("binaries/ffmpeg", "/tmp/.mount_doesNotExist/usr/bin/ffmpeg");
    QCOMPARE(AvconvInfo::ffmpegExecutable(), pathFfmpeg());
}

void TestAvconvInfo_sV::testUserChoice()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString own = dir.filePath("my-ffmpeg");
    writeExecutable(own);
    writeExecutable(QCoreApplication::applicationDirPath() + "/ffmpeg");

    QSettings().setValue("binaries/ffmpeg", own);
    QCOMPARE(AvconvInfo::ffmpegExecutable(), own);
}

void TestAvconvInfo_sV::testBundledBeforePath()
{
    const QString bundled = QCoreApplication::applicationDirPath() + "/ffmpeg";
    writeExecutable(bundled);
    QCOMPARE(AvconvInfo::bundledExecutable(), QFileInfo(bundled).absoluteFilePath());
    QCOMPARE(AvconvInfo::ffmpegExecutable(), QFileInfo(bundled).absoluteFilePath());
}
