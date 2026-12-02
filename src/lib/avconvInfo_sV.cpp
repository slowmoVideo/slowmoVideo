#include "avconvInfo_sV.h"

#include <QProcess>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QCoreApplication>
#include <QDebug>

AvconvInfo::AvconvInfo() :
    m_executablePath(""),
    m_dist(Dist_avconv)
{}


bool AvconvInfo::testAvconvExecutable(QString path)
{
    QProcess ffmpeg(NULL);
    QStringList args;
    args << "-version";
    ffmpeg.start(path, args);
    ffmpeg.waitForFinished(5000);
    QByteArray output = ffmpeg.readAllStandardOutput();
    return output.size() > 0;

}
QString AvconvInfo::bundledExecutable()
{
    if (QCoreApplication::instance() == nullptr) {
        return QString();
    }
    const QFileInfo bundled(QCoreApplication::applicationDirPath() + "/ffmpeg");
    if (bundled.isFile() && bundled.isExecutable()) {
        return bundled.absoluteFilePath();
    }
    return QString();
}

QString AvconvInfo::ffmpegExecutable()
{
    const QString configured = QSettings().value("binaries/ffmpeg").toString().trimmed();
    const bool userChoice = configured.contains('/');
    if (userChoice) {
        const QFileInfo info(configured);
        if (info.isFile() && info.isExecutable()) {
            return configured;
        }
        qDebug() << "Configured ffmpeg" << configured << "does not exist; using automatic detection.";
    }

    const QString bundled = bundledExecutable();
    if (!bundled.isEmpty()) {
        return bundled;
    }

    // A bare program name in the settings (e.g. "avconv") is still looked up in the PATH first.
    QStringList names;
    if (!userChoice && !configured.isEmpty()) {
        names << configured;
    }
    names << "ffmpeg" << "avconv";
    for (const QString &name : names) {
        const QString found = QStandardPaths::findExecutable(name);
        if (!found.isEmpty()) {
            return found;
        }
    }
    return "ffmpeg";
}

bool AvconvInfo::locate(QString executablePath)
{
    const QString path = executablePath.isEmpty() ? ffmpegExecutable() : executablePath;

    if (testAvconvExecutable(path)) {
        m_executablePath = path;
        identify();
        printInfo();
        return true;
    }

    qDebug() << "No working avconv/ffmpeg found at" << path;
    return false;
}

void AvconvInfo::identify()
{
    QProcess ffmpeg(NULL);
    QStringList args;
    args << "-version";
    ffmpeg.start(m_executablePath, args);
    ffmpeg.waitForFinished(5000);
    QByteArray output = ffmpeg.readAllStandardOutput();
    if (output.indexOf("avconv") >= 0) {
        m_dist = Dist_avconv;
    } else {
        m_dist = Dist_ffmpeg;
    }
}

void AvconvInfo::printInfo() const
{
    qDebug() << "Found avconv/ffmpeg executable at " << m_executablePath <<
                "\n\tDistribution: " << (m_dist == Dist_avconv ? "avconv" : "ffmpeg");
}

QString AvconvInfo::executablePath() const
{
    return m_executablePath;
}
QString AvconvInfo::optionSameQuant() const
{
    if (m_dist == Dist_avconv) {
        return "-same_quant";
    } else {
        return "-sameq";
    }
}
