#include "testCacheLocation_sV.h"

#include "../project/project_sV.h"
#include "../project/projectPreferences_sV.h"
#include "../project/cacheLocation_sV.h"
#include "../project/abstractFlowSource_sV.h"
#include "../project/xmlProjectRW_sV.h"

#include <QtCore/QTemporaryDir>
#include <QtCore/QUuid>
#include <QtCore/QStandardPaths>
#include <QUndoStack>

namespace {
void writeFile(const QString &filename, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(filename).absolutePath());
    QFile file(filename);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(content);
}
QByteArray readFile(const QString &filename)
{
    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }
    return file.readAll();
}
Project_sV *load(const QString &filename)
{
    return XmlProjectRW_sV::loadProject(filename);
}
}

void TestCacheLocation_sV::initTestCase()
{
    // testAll.cpp enables the test mode of QStandardPaths: the cache root is in ~/.qttest, not in ~/.cache
    QVERIFY(QStandardPaths::isTestModeEnabled());
}

void TestCacheLocation_sV::cleanupTestCase()
{
    QDir(CacheLocation_sV::root()).removeRecursively();
}

void TestCacheLocation_sV::slotTestRoot()
{
    QCOMPARE(CacheLocation_sV::root(),
             QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + "/slowmoVideo");
    QVERIFY(CacheLocation_sV::root().contains("/.qttest/"));
}

void TestCacheLocation_sV::slotTestProjectId()
{
    QTemporaryDir dir;
    Project_sV a;
    Project_sV b;
    QVERIFY(!QUuid::fromString(a.projectId()).isNull());
    QVERIFY(a.projectId() != b.projectId());

    const QString filename = dir.filePath("a.sVproj");
    XmlProjectRW_sV::saveProject(&a, filename);
    QScopedPointer<Project_sV> loaded(load(filename));
    QCOMPARE(loaded->projectId(), a.projectId());
    QVERIFY(loaded->undoStack()->isClean());
}

void TestCacheLocation_sV::slotTestIdOfOldProject()
{
    QTemporaryDir dir;
    Project_sV project;
    const QString filename = dir.filePath("old.sVproj");
    XmlProjectRW_sV::saveProject(&project, filename);
    QString content = QString::fromUtf8(readFile(filename));
    content.remove(QRegularExpression("<cache [^>]*/>"));
    QVERIFY(!content.contains("projectId"));
    writeFile(filename, content.toUtf8());

    const QString copy = dir.filePath("sub/copy.sVproj");
    writeFile(copy, content.toUtf8());

    // An old project gets an ID derived from its path when opened (003 B12): the same on every
    // load, so that renders before the first save share one cache folder. It is not modified,
    // and the ID is written with the next save.
    QScopedPointer<Project_sV> loaded(load(filename));
    const QString id = loaded->projectId();
    QCOMPARE(id, CacheLocation_sV::pathProjectId(filename));
    QCOMPARE(id.size(), 24);
    QVERIFY(QRegularExpression("^[0-9a-f]{24}$").match(id).hasMatch());
    QVERIFY(id != project.projectId());
    QVERIFY(loaded->undoStack()->isClean());
    QScopedPointer<Project_sV> second(load(filename));
    QCOMPARE(second->projectId(), id);
    QCOMPARE(CacheLocation_sV::pathProjectId(dir.filePath("sub/../old.sVproj")), id);

    // Another path, another ID
    QScopedPointer<Project_sV> other(load(copy));
    QVERIFY(other->projectId() != id);

    // Saved: the ID in the file wins, also after the file is moved
    XmlProjectRW_sV::saveProject(loaded.data(), filename);
    QVERIFY(readFile(filename).contains(id.toUtf8()));
    QScopedPointer<Project_sV> again(load(filename));
    QCOMPARE(again->projectId(), id);
    const QString moved = dir.filePath("moved.sVproj");
    QVERIFY(QFile::rename(filename, moved));
    QScopedPointer<Project_sV> afterMove(load(moved));
    QCOMPARE(afterMove->projectId(), id);
}

void TestCacheLocation_sV::slotTestPathLayout()
{
    QTemporaryDir dir;
    const QString root = CacheLocation_sV::root();

    // Two projects in one folder have separate caches (#189)
    Project_sV a;
    Project_sV b;
    a.setProjectFilename(dir.filePath("a.sVproj"));
    b.setProjectFilename(dir.filePath("b.sVproj"));
    QCOMPARE(a.projectCacheDir().absolutePath(), root + "/projects/" + a.projectId());
    QCOMPARE(a.projectCacheDir("flow").absolutePath(), root + "/projects/" + a.projectId() + "/flow");
    QVERIFY(a.projectCacheDir() != b.projectCacheDir());
    QVERIFY(a.flowSource()->flowPath(1, 2).startsWith(a.projectCacheDir().absolutePath() + "/"));

    // Next to the project file
    a.setCacheNextToProject(true);
    QCOMPARE(a.projectCacheDir().absolutePath(), dir.filePath("a.sVcache"));
    QVERIFY(a.flowSource()->flowPath(1, 2).startsWith(dir.filePath("a.sVcache") + "/"));
    // … only if there is a project file
    Project_sV unsaved;
    unsaved.setCacheNextToProject(true);
    QCOMPARE(unsaved.projectCacheDir().absolutePath(), root + "/projects/" + unsaved.projectId());

    // Source tier
    QCOMPARE(CacheLocation_sV::sourceDir("abc", "frames/small").absolutePath(), root + "/sources/abc/frames/small");

    // Nothing is created before something is written
    QVERIFY(!a.projectCacheDir().exists());
    QVERIFY(!b.projectCacheDir().exists());
}

void TestCacheLocation_sV::slotTestFingerprint()
{
    QTemporaryDir dir;
    const QDateTime mtime = QDateTime::currentDateTime().addDays(-1);
    QByteArray content(3 * 1024 * 1024, 'x');
    content[2 * 1024 * 1024 + 5] = 'y'; // only in the last MiB
    auto create = [&](const QString &name, const QByteArray &data) {
        const QString path = dir.filePath(name);
        writeFile(path, data);
        QFile file(path);
        file.open(QIODevice::ReadWrite);
        file.setFileTime(mtime, QFileDevice::FileModificationTime);
        return path;
    };

    // Same file at another place: same fingerprint (a moved source keeps its cache)
    const QString a = create("a/clip.mp4", content);
    const QString b = create("b/moved.mp4", content);
    QCOMPARE(CacheLocation_sV::sourceFingerprint({a}), CacheLocation_sV::sourceFingerprint({b}));
    QVERIFY(!CacheLocation_sV::sourceFingerprint({a}).isEmpty());

    // Changed content at the end, or another modification time: different
    QByteArray changed = content;
    changed[2 * 1024 * 1024 + 5] = 'z';
    const QString c = create("c/clip.mp4", changed);
    QVERIFY(CacheLocation_sV::sourceFingerprint({a}) != CacheLocation_sV::sourceFingerprint({c}));
    writeFile(b, content);
    QVERIFY(CacheLocation_sV::sourceFingerprint({a}) != CacheLocation_sV::sourceFingerprint({b}));

    // Image sequences: file names define the order and are part of it
    const QString i1 = create("img/0001.png", "one");
    const QString i2 = create("img/0002.png", "two");
    const QString j1 = create("img2/0001.png", "one");
    const QString j2 = create("img2/0002.png", "two");
    const QString k2 = create("img3/0003.png", "two");
    QCOMPARE(CacheLocation_sV::sourceFingerprint({i1, i2}), CacheLocation_sV::sourceFingerprint({j1, j2}));
    QVERIFY(CacheLocation_sV::sourceFingerprint({i1, i2}) != CacheLocation_sV::sourceFingerprint({j1, k2}));

    QVERIFY(CacheLocation_sV::sourceFingerprint({}).isEmpty());
}

void TestCacheLocation_sV::slotTestMovedProject()
{
    QTemporaryDir dir;
    Project_sV project;
    const QString filename = dir.filePath("one/p.sVproj");
    QDir().mkpath(dir.filePath("one"));
    XmlProjectRW_sV::saveProject(&project, filename);
    writeFile(project.projectCacheDir("flow/orig").absoluteFilePath("f.sVflow"), "flow");

    // Moved to another folder: the cache is found by the ID
    QDir().mkpath(dir.filePath("two"));
    QVERIFY(QFile::rename(filename, dir.filePath("two/p.sVproj")));
    QScopedPointer<Project_sV> loaded(load(dir.filePath("two/p.sVproj")));
    QCOMPARE(readFile(loaded->projectCacheDir("flow/orig").absoluteFilePath("f.sVflow")), QByteArray("flow"));
    QVERIFY(QDir(project.projectCacheDir()).removeRecursively());
}

void TestCacheLocation_sV::slotTestMovedProjectWithCacheNextToIt()
{
    QTemporaryDir dir;
    Project_sV project;
    QDir().mkpath(dir.filePath("one"));
    project.setProjectFilename(dir.filePath("one/p.sVproj"));
    project.setCacheNextToProject(true);
    XmlProjectRW_sV::saveProject(&project, project.projectFilename());
    writeFile(project.projectCacheDir("flow/orig").absoluteFilePath("f.sVflow"), "flow");
    QVERIFY(QFileInfo::exists(dir.filePath("one/p.sVcache/flow/orig/f.sVflow")));

    // Project file and its cache folder moved together
    QVERIFY(QDir().rename(dir.filePath("one"), dir.filePath("two")));
    QScopedPointer<Project_sV> loaded(load(dir.filePath("two/p.sVproj")));
    QVERIFY(loaded->cacheNextToProject());
    QCOMPARE(loaded->projectCacheDir().absolutePath(), dir.filePath("two/p.sVcache"));
    QCOMPARE(readFile(loaded->flowSource()->flowPath(0, 1).section('/', 0, -3) + "/orig/f.sVflow"), QByteArray("flow"));
}

void TestCacheLocation_sV::slotTestOptionMovesCache()
{
    QTemporaryDir dir;
    Project_sV project;
    project.setProjectFilename(dir.filePath("p.sVproj"));
    const QString inRoot = project.projectCacheDir().absolutePath();
    writeFile(project.projectCacheDir("flow/small").absoluteFilePath("f.sVflow"), "flow");

    QVERIFY(project.setCacheNextToProject(true));
    QCOMPARE(readFile(dir.filePath("p.sVcache/flow/small/f.sVflow")), QByteArray("flow"));
    QVERIFY(!QFileInfo::exists(inRoot));

    QVERIFY(project.setCacheNextToProject(false));
    QCOMPARE(readFile(inRoot + "/flow/small/f.sVflow"), QByteArray("flow"));
    QVERIFY(!QFileInfo::exists(dir.filePath("p.sVcache")));
    QVERIFY(QDir(inRoot).removeRecursively());
}

void TestCacheLocation_sV::slotTestOptionNotSaved()
{
    // The option was changed (and the cache moved), but the project was not saved:
    // the cache is found at the other place when the project is opened.
    QTemporaryDir dir;
    Project_sV project;
    const QString filename = dir.filePath("p.sVproj");
    project.setProjectFilename(filename);
    project.setCacheNextToProject(true);
    XmlProjectRW_sV::saveProject(&project, filename);
    writeFile(project.projectCacheDir().absoluteFilePath("x"), "x");
    project.setCacheNextToProject(false);

    QScopedPointer<Project_sV> loaded(load(filename));
    QVERIFY(!loaded->cacheNextToProject());
    QCOMPARE(readFile(loaded->projectCacheDir().absoluteFilePath("x")), QByteArray("x"));
    QVERIFY(QDir(loaded->projectCacheDir()).removeRecursively());
}

void TestCacheLocation_sV::slotTestSaveAs()
{
    QTemporaryDir dir;
    Project_sV project;
    const QString original = dir.filePath("original.sVproj");
    XmlProjectRW_sV::saveProject(&project, original);
    const QString originalId = project.projectId();
    const QString originalFlow = project.projectCacheDir("flow/orig").absoluteFilePath("f.sVflow");
    writeFile(originalFlow, "edited");

    // Save As: new ID, the cache is copied
    const QString copy = dir.filePath("copy.sVproj");
    QVERIFY(project.becomeCopy(copy));
    XmlProjectRW_sV::saveProject(&project, copy);
    QVERIFY(project.projectId() != originalId);
    const QString copiedFlow = project.projectCacheDir("flow/orig").absoluteFilePath("f.sVflow");
    QVERIFY(copiedFlow != originalFlow);
    QCOMPARE(readFile(copiedFlow), QByteArray("edited"));
    QVERIFY(project.flowSource()->flowPath(1, 2).startsWith(project.projectCacheDir().absolutePath() + "/"));

    // Editing flow in the copy does not change the original
    writeFile(copiedFlow, "edited in the copy");
    QScopedPointer<Project_sV> loadedOriginal(load(original));
    QCOMPARE(loadedOriginal->projectId(), originalId);
    QCOMPARE(readFile(loadedOriginal->projectCacheDir("flow/orig").absoluteFilePath("f.sVflow")), QByteArray("edited"));
    QScopedPointer<Project_sV> loadedCopy(load(copy));
    QCOMPARE(loadedCopy->projectId(), project.projectId());

    // With the cache next to the project file
    project.setCacheNextToProject(true);
    QVERIFY(project.becomeCopy(dir.filePath("third.sVproj")));
    QCOMPARE(readFile(dir.filePath("third.sVcache/flow/orig/f.sVflow")), QByteArray("edited in the copy"));
    QCOMPARE(readFile(dir.filePath("copy.sVcache/flow/orig/f.sVflow")), QByteArray("edited in the copy"));

    QVERIFY(loadedOriginal->projectCacheDir().removeRecursively());
}

void TestCacheLocation_sV::slotTestOldCacheFolders()
{
    QTemporaryDir dir;
    Project_sV project;
    const QString filename = dir.filePath("p.sVproj");
    XmlProjectRW_sV::saveProject(&project, filename);
    QVERIFY(project.oldCacheFolders().isEmpty());

    writeFile(dir.filePath("frames/small/frame00001.png"), "f");
    writeFile(dir.filePath("cache/oFlowOrig/forward-1-2.sVflow"), "f");
    writeFile(dir.filePath("rendered/rendered-00001.png"), "f");
    writeFile(dir.filePath("other/keep.txt"), "k");
    QStringList expected = {dir.filePath("frames"), dir.filePath("cache"), dir.filePath("rendered")};
    QCOMPARE(project.oldCacheFolders(), expected);

    // A folder holding render output (or input) is not an old cache
    project.preferences()->imagesOutputDir() = dir.filePath("rendered/mine");
    expected.removeLast();
    QCOMPARE(project.oldCacheFolders(), expected);

    // Delete removes exactly those folders
    QVERIFY(project.deleteOldCacheFolders());
    QVERIFY(!QFileInfo::exists(dir.filePath("frames")));
    QVERIFY(!QFileInfo::exists(dir.filePath("cache")));
    QVERIFY(QFileInfo::exists(dir.filePath("rendered/rendered-00001.png")));
    QVERIFY(QFileInfo::exists(dir.filePath("other/keep.txt")));
    QVERIFY(QFileInfo::exists(filename));

    // The answer is stored in the project file
    QVERIFY(!project.oldCacheHandled());
    project.setOldCacheHandled(true);
    XmlProjectRW_sV::saveProject(&project, filename);
    QScopedPointer<Project_sV> loaded(load(filename));
    QVERIFY(loaded->oldCacheHandled());
}
