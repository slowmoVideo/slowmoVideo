#ifndef AVCONVINFO_H
#define AVCONVINFO_H

#include "../lib/defs_sV.hpp"
#include <QtCore/QString>

class AvconvInfo
{
public:
    enum Distribution { Dist_ffmpeg, Dist_avconv };


    static bool testAvconvExecutable(QString path);

    /**
     * The ffmpeg program to run. Order:
     * 1. binaries/ffmpeg from the settings, if the user chose a program there;
     * 2. ffmpeg next to the slowmoVideo executable (bundled in the AppImage);
     * 3. ffmpeg (or avconv) from the PATH.
     * An empty setting or a bare program name (the old default "ffmpeg") means automatic.
     * The result is never stored, because the AppImage mount path changes on each start.
     */
    static QString ffmpegExecutable();

    /// Path of the bundled ffmpeg, or an empty string if there is none.
    static QString bundledExecutable();


    AvconvInfo();

    bool locate(QString executablePath = "");

    QString executablePath() const;
    QString optionSameQuant() const;

    Distribution distribution() const;
    void printInfo() const;

private:
    void identify();

    QString m_executablePath;
    Distribution m_dist;
};

#endif // AVCONVINFO_H
