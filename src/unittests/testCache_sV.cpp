#include "testCache_sV.h"

#include "../project/abstractFlowSource_sV.h"
#include "../project/cacheLocation_sV.h"
#include "../project/cache_sV.h"
#include "../project/diskCache_sV.h"
#include "../project/project_sV.h"
#include "../project/videoFrameSource_sV.h"
#include "flowField_sV.h"
#include "flowRW_sV.h"

#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QThread>

#include <atomic>
#include <thread>

namespace {

std::shared_ptr<const QByteArray> bytes(int n)
{
    return std::make_shared<const QByteArray>(n, 'x');
}

void writeFile(const QString &path, qint64 size, int ageDays)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QByteArray(size, 'x'));
    f.close();
    const QDateTime time = QDateTime::currentDateTime().addDays(-ageDays);
    QVERIFY(f.open(QIODevice::ReadWrite));
    f.setFileTime(time, QFileDevice::FileModificationTime);
}

/// Marks a cache folder as used \c ageDays ago
void lastUsed(const QString &dir, int ageDays)
{
    writeFile(dir + "/.last-used", 1, ageDays);
}

const qint64 MB = 1000 * 1000;

}

void TestCache_sV::init()
{
    // The test-mode cache root (~/.qttest/cache/slowmoVideo, testAll.cpp)
    QVERIFY(QStandardPaths::isTestModeEnabled());
    QDir(CacheLocation_sV::root()).removeRecursively();
}

void TestCache_sV::slotTestLruOrder()
{
    Cache_sV cache(100);
    cache.put<QByteArray>("a", bytes(40), 40);
    cache.put<QByteArray>("b", bytes(40), 40);
    QVERIFY(cache.get<QByteArray>("a")); // a is now more recently used than b
    cache.put<QByteArray>("c", bytes(40), 40);
    QVERIFY(cache.contains("a"));
    QVERIFY(!cache.contains("b"));
    QVERIFY(cache.contains("c"));
    QCOMPARE(cache.stats().evictions, qint64(1));
}

void TestCache_sV::slotTestByteAccounting()
{
    Cache_sV cache(100);
    cache.put<QByteArray>("a", bytes(30), 30);
    cache.put<QByteArray>("b", bytes(20), 20);
    QCOMPARE(cache.stats().bytes, qint64(50));
    QCOMPARE(cache.stats().entries, 2);
    cache.put<QByteArray>("a", bytes(10), 10); // replaces
    QCOMPARE(cache.stats().bytes, qint64(30));
    QCOMPARE(cache.stats().entries, 2);
    cache.put<QByteArray>("huge", bytes(101), 101); // larger than the budget: not stored
    QVERIFY(!cache.contains("huge"));
    QCOMPARE(cache.stats().bytes, qint64(30));

    cache.put<QByteArray>("flow:x:1", bytes(5), 5);
    cache.put<QByteArray>("flow:x:2", bytes(5), 5);
    cache.removePrefix("flow:x:");
    QCOMPARE(cache.stats().bytes, qint64(30));
    QCOMPARE(cache.stats().entries, 2);

    cache.setBudget(15); // evicts a (older) first; b (20) does not fit either
    QVERIFY(cache.stats().bytes <= 15);
    QVERIFY(!cache.contains("b"));
    cache.clear();
    QCOMPARE(cache.stats().bytes, qint64(0));
    QCOMPARE(cache.stats().entries, 0);

    // A value stays valid for its users after it was evicted
    Cache_sV small(10);
    small.put<QByteArray>("v", bytes(8), 8);
    std::shared_ptr<const QByteArray> v = small.get<QByteArray>("v");
    small.clear();
    QCOMPARE(v->size(), 8);
}

void TestCache_sV::slotTestConcurrentCompute()
{
    Cache_sV cache(1000);
    std::atomic<int> computed(0);
    std::vector<std::thread> threads;
    std::vector<std::shared_ptr<const QByteArray> > results(8);
    for (int i = 0; i < 8; i++) {
        threads.emplace_back([&, i]() {
            results[i] = cache.getOrCompute<QByteArray>("key", [&]() {
                computed++;
                QThread::msleep(100);
                return bytes(10);
            }, [](const QByteArray &b) { return qint64(b.size()); });
        });
    }
    for (std::thread &t : threads) {
        t.join();
    }
    QCOMPARE(computed.load(), 1);
    for (const auto &r : results) {
        QCOMPARE(r.get(), results[0].get());
    }
}

void TestCache_sV::slotTestComputeError()
{
    Cache_sV cache(1000);
    std::atomic<int> failed(0);
    std::vector<std::thread> threads;
    for (int i = 0; i < 4; i++) {
        threads.emplace_back([&]() {
            try {
                cache.getOrCompute<QByteArray>("bad", [&]() -> std::shared_ptr<const QByteArray> {
                    QThread::msleep(50);
                    throw Error_sV("cannot");
                }, [](const QByteArray &b) { return qint64(b.size()); });
            } catch (Error_sV &err) {
                if (err.message() == "cannot") {
                    failed++;
                }
            }
        });
    }
    for (std::thread &t : threads) {
        t.join();
    }
    QCOMPARE(failed.load(), 4);
    QVERIFY(!cache.contains("bad"));
    // Computed again next time
    QVERIFY(cache.getOrCompute<QByteArray>("bad", []() { return bytes(3); },
                                           [](const QByteArray &b) { return qint64(b.size()); }));
}

void TestCache_sV::slotTestDiskBudgetOrder()
{
    const QString root = CacheLocation_sV::root();
    writeFile(root + "/sources/old/proxy/seg-00000.mkv", 3 * MB, 10);
    lastUsed(root + "/sources/old", 10);
    writeFile(root + "/sources/new/proxy/seg-00000.mkv", 3 * MB, 1);
    lastUsed(root + "/sources/new", 1);
    writeFile(root + "/sources/open/proxy/seg-00000.mkv", 3 * MB, 20);
    lastUsed(root + "/sources/open", 20);
    writeFile(root + "/projects/p1/motionBlur/orig/a.png", 3 * MB, 5);
    writeFile(root + "/projects/p1/flow/orig/dis-forward-1-2.sVflow", 3 * MB, 30);
    lastUsed(root + "/projects/p1", 5);

    // 15 MB used. Budget 12.5 MB: only the oldest (old, 10 days) goes.
    DiskCache_sV::enforceBudget("current", "open", qint64(12.5 * MB));
    QVERIFY(!QFileInfo::exists(root + "/sources/old"));
    QVERIFY(QFileInfo::exists(root + "/sources/new"));
    QVERIFY(QFileInfo::exists(root + "/projects/p1/motionBlur"));

    DiskCache_sV::enforceBudget("current", "open", qint64(9.5 * MB)); // then p1's motion blur (5 days)
    QVERIFY(!QFileInfo::exists(root + "/projects/p1/motionBlur"));
    QVERIFY(QFileInfo::exists(root + "/sources/new"));

    // Edited flow and the open source are never removed
    DiskCache_sV::enforceBudget("current", "open", 1 * MB);
    QVERIFY(!QFileInfo::exists(root + "/sources/new"));
    QVERIFY(QFileInfo::exists(root + "/sources/open/proxy/seg-00000.mkv"));
    QVERIFY(QFileInfo::exists(root + "/projects/p1/flow/orig/dis-forward-1-2.sVflow"));
}

void TestCache_sV::slotTestDiskBudgetCurrentProject()
{
    const QString root = CacheLocation_sV::root();
    writeFile(root + "/projects/other/motionBlur/orig/x.png", 2 * MB, 1);
    lastUsed(root + "/projects/other", 1);
    for (int i = 0; i < 5; i++) {
        writeFile(root + QString("/projects/current/motionBlur/orig/%1.png").arg(i), 1 * MB, 10 - i);
    }
    lastUsed(root + "/projects/current", 0);
    // 7 MB; budget 4 MB: first the other project (although used more recently), then the oldest
    // motion blur frames of the open project
    DiskCache_sV::enforceBudget("current", "", 4 * MB);
    QVERIFY(!QFileInfo::exists(root + "/projects/other/motionBlur"));
    QVERIFY(!QFileInfo::exists(root + "/projects/current/motionBlur/orig/0.png"));
    QVERIFY(QFileInfo::exists(root + "/projects/current/motionBlur/orig/2.png"));
    QVERIFY(QFileInfo::exists(root + "/projects/current/motionBlur/orig/4.png"));
    QVERIFY(CacheLocation_sV::diskUsage(root) <= 4 * MB);
}

void TestCache_sV::slotTestClear()
{
    const QString root = CacheLocation_sV::root();
    writeFile(root + "/sources/s1/index.bin", 100, 0);
    writeFile(root + "/sources/open/index.bin", 100, 0);
    writeFile(root + "/projects/p1/motionBlur/orig/a.png", 100, 0);
    writeFile(root + "/projects/p1/flow/orig/f.sVflow", 100, 0);
    writeFile(root + "/projects/p2/motionBlur/orig/a.png", 100, 0);
    QCOMPARE(DiskCache_sV::editedFlowUsage(QDir(root + "/projects/p1")), qint64(100));
    QCOMPARE(DiskCache_sV::editedFlowUsageAll(), qint64(100));

    DiskCache_sV::clearProject(QDir(root + "/projects/p1"), false);
    QVERIFY(!QFileInfo::exists(root + "/projects/p1/motionBlur"));
    QVERIFY(QFileInfo::exists(root + "/projects/p1/flow/orig/f.sVflow"));

    DiskCache_sV::clearAll(false, "open");
    QVERIFY(!QFileInfo::exists(root + "/sources/s1"));
    QVERIFY(QFileInfo::exists(root + "/sources/open/index.bin"));
    QVERIFY(!QFileInfo::exists(root + "/projects/p2"));
    QVERIFY(QFileInfo::exists(root + "/projects/p1/flow/orig/f.sVflow"));

    DiskCache_sV::clearAll(true, "open");
    QVERIFY(!QFileInfo::exists(root + "/projects/p1"));
    QVERIFY(QFileInfo::exists(root + "/sources/open/index.bin"));
}

void TestCache_sV::slotTestEditedFlow()
{
    // A small video made with the ffmpeg program
    const QString clip = m_dir.filePath("flow.mp4");
    QProcess p;
    p.start("ffmpeg", QStringList() << "-hide_banner" << "-loglevel" << "error" << "-y" << "-f" << "lavfi"
            << "-i" << "testsrc2=s=160x120:r=25:d=1" << "-c:v" << "libx264" << "-pix_fmt" << "yuv420p" << clip);
    QVERIFY(p.waitForFinished(60000) && p.exitCode() == 0);

    Project_sV project;
    project.setProjectFilename(m_dir.filePath("flow.sVproj"));
    project.loadFrameSource(new VideoFrameSource_sV(&project, clip));
    AbstractFlowSource_sV *flow = project.flowSource();

    // Computed flow is kept in memory only
    std::shared_ptr<const FlowField_sV> computed = project.requestFlow(3, 4, FrameSize_Orig);
    QVERIFY(computed);
    QCOMPARE(computed->width(), 160);
    QVERIFY(!QFileInfo::exists(flow->flowPath(3, 4, FrameSize_Orig)));
    QCOMPARE(project.requestFlow(3, 4, FrameSize_Orig).get(), computed.get());

    // Exported for editing: forward and backward, as .sVflow v2
    const QString file = flow->exportForEditing(3, FrameSize_Orig);
    QCOMPARE(file, flow->flowPath(3, 4, FrameSize_Orig));
    QVERIFY(QFileInfo::exists(flow->flowPath(4, 3, FrameSize_Orig)));
    QCOMPARE(int(FlowRW_sV::readInfo(file.toStdString()).version), 2);

    // Edited in the "flow editor": it is used instead of the computed flow, also after reopening
    {
        std::unique_ptr<FlowField_sV> edited(FlowRW_sV::load(file.toStdString()));
        edited->setX(10, 10, 42.f);
        QThread::msleep(20); // a new modification time
        FlowRW_sV::save(file.toStdString(), edited.get());
    }
    QCOMPARE(project.requestFlow(3, 4, FrameSize_Orig)->x(10, 10), 42.f);
    {
        Project_sV reopened;
        reopened.setProjectFilename(project.projectFilename());
        reopened.setProjectId(project.projectId());
        reopened.loadFrameSource(new VideoFrameSource_sV(&reopened, clip));
        QCOMPARE(reopened.requestFlow(3, 4, FrameSize_Orig)->x(10, 10), 42.f);
    }

    // Damaged: reported, renamed, and the computed flow is used
    QFile f(file);
    QVERIFY(f.open(QIODevice::ReadWrite));
    f.seek(1000);
    f.write("garbage");
    f.close();
    QSignalSpy warnings(&project, &Project_sV::signalWarning);
    std::shared_ptr<const FlowField_sV> fallback = project.requestFlow(3, 4, FrameSize_Orig);
    QCOMPARE(warnings.count(), 1);
    const QString message = warnings.at(0).at(0).toString();
    QVERIFY2(message.contains("frame 3 to 4") && message.contains("checksum"), qPrintable(message));
    QVERIFY(!QFileInfo::exists(file));
    QVERIFY(QFileInfo::exists(file + ".damaged"));
    QCOMPARE(fallback.get(), computed.get());
}
