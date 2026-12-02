#include "testVideoInfo_sV.h"
#include "../lib/videoInfo_sV.h"

// Output of `ffmpeg -i <file> -f null /dev/null` (ffmpeg 8.0, version header removed)
static const char *outputHd = R"(Input #0, mov,mp4,m4a,3gp,3g2,mj2, from 'hd.mp4':
  Metadata:
    major_brand     : isom
    minor_version   : 512
    compatible_brands: isomiso2avc1mp41
    encoder         : Lavf62.3.100
  Duration: 00:00:01.00, start: 0.000000, bitrate: 15508 kb/s
  Stream #0:0[0x1](und): Video: h264 (Constrained Baseline) (avc1 / 0x31637661), yuv420p(progressive), 1920x1080 [SAR 1:1 DAR 16:9], 15500 kb/s, 29.97 fps, 29.97 tbr, 30k tbn (default)
    Metadata:
      handler_name    : VideoHandler
      vendor_id       : [0][0][0][0]
      encoder         : Lavc62.11.100 libx264
Stream mapping:
  Stream #0:0 -> #0:0 (h264 (native) -> wrapped_avframe (native))
Press [q] to stop, [?] for help
Output #0, null, to '/dev/null':
  Metadata:
    major_brand     : isom
    minor_version   : 512
    compatible_brands: isomiso2avc1mp41
    encoder         : Lavf62.3.100
  Stream #0:0(und): Video: wrapped_avframe, yuv420p(progressive), 1920x1080 [SAR 1:1 DAR 16:9], q=2-31, 200 kb/s, 29.97 fps, 29.97 tbn (default)
    Metadata:
      encoder         : Lavc62.11.100 wrapped_avframe
      handler_name    : VideoHandler
      vendor_id       : [0][0][0][0]
[out#0/null @ 0x5bcba76edf80] video:12KiB audio:0KiB subtitle:0KiB other streams:0KiB global headers:0KiB muxing overhead: unknown
frame=   30 fps=0.0 q=-0.0 Lsize=N/A time=00:00:01.00 bitrate=N/A speed=32.2x elapsed=0:00:00.03
)";

// Shortened, with two progress lines; the last one counts
static const char *outputSmall = R"(Input #0, mov,mp4,m4a,3gp,3g2,mj2, from 'in.mp4':
  Duration: 00:00:02.00, start: 0.000000, bitrate: 276 kb/s
  Stream #0:0[0x1](und): Video: h264 (High) (avc1 / 0x31637661), yuv420p(progressive), 320x240 [SAR 1:1 DAR 4:3], 270 kb/s, 25 fps, 25 tbr, 12800 tbn (default)
Output #0, null, to '/dev/null':
  Stream #0:0(und): Video: wrapped_avframe, yuv420p(progressive), 320x240 [SAR 1:1 DAR 4:3], q=2-31, 200 kb/s, 25 fps, 25 tbn (default)
frame=   12 fps=0.0 q=-0.0 size=N/A time=00:00:00.48 bitrate=N/A speed=10x elapsed=0:00:00.01
frame=   50 fps=0.0 q=-0.0 Lsize=N/A time=00:00:02.00 bitrate=N/A speed=78.3x elapsed=0:00:00.02
)";

void TestVideoInfo_sV::testParseHd()
{
    VideoInfoSV info = parseVideoInfo(QString(outputHd));
    QCOMPARE(info.width, 1920);
    QCOMPARE(info.height, 1080);
    QCOMPARE(info.framesCount, int64_t(30));
    QCOMPARE(info.streamsCount, 1);
    QVERIFY(info.frameRateDen > 0);
    QVERIFY(qAbs(double(info.frameRateNum)/info.frameRateDen - 29.97) < 0.01);
}

void TestVideoInfo_sV::testParseSmall()
{
    VideoInfoSV info = parseVideoInfo(QString(outputSmall));
    QCOMPARE(info.width, 320);
    QCOMPARE(info.height, 240);
    QCOMPARE(info.framesCount, int64_t(50));
    QVERIFY(info.frameRateDen > 0);
    QVERIFY(qAbs(double(info.frameRateNum)/info.frameRateDen - 25) < 0.01);
}

void TestVideoInfo_sV::testParseNoVideo()
{
    VideoInfoSV info = parseVideoInfo(QString("in.mp4: No such file or directory\n"));
    QVERIFY(info.streamsCount <= 0);
}
