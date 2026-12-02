#include "testXmlProjectRW_sV.h"
#include "../project/xmlProjectRW_sV.h"
#include "../project/nodeList_sV.h"
#include "../project/projectPreferences_sV.h"

void TestXmlProjectRW_sV::initTestCase()
{
    // The QCoreApplication is created in main() (testAll.cpp)
}
void TestXmlProjectRW_sV::cleanupTestCase()
{
}

void TestXmlProjectRW_sV::init()
{
    m_project = new Project_sV(QDir::tempPath());

    m_project->nodes()->add(Node_sV(0,0));
    m_project->nodes()->add(Node_sV(1,1));
    m_project->nodes()->setCurveType(.5, CurveType_Bezier);
    (*m_project->nodes())[0].setRightNodeHandle(.5, 2);
    (*m_project->nodes())[1].setLeftNodeHandle(-.4, -2);
}

void TestXmlProjectRW_sV::slotTestHandles()
{
    XmlProjectRW_sV rw;
    const QString filename = QString("%1/xprTest.sVproj").arg(QDir::tempPath());
    rw.saveProject(m_project, filename);
    Project_sV *loaded = rw.loadProject(filename);
    qDebug() << "Node handles: "
             << toString(loaded->nodes()->at(0).rightNodeHandle()) << "/"
             << toString(m_project->nodes()->at(0).rightNodeHandle());
    qDebug() << "Node handles: "
             << toString(loaded->nodes()->at(1).leftNodeHandle()) << "/"
             << toString(m_project->nodes()->at(1).leftNodeHandle());
    QVERIFY(loaded->nodes()->at(0).rightNodeHandle() == m_project->nodes()->at(0).rightNodeHandle());
    QVERIFY(loaded->nodes()->at(1).leftNodeHandle() == m_project->nodes()->at(1).leftNodeHandle());
    delete loaded;
}

namespace {
QString readFile(const QString &filename)
{
    QFile file(filename);
    file.open(QIODevice::ReadOnly);
    return QString::fromUtf8(file.readAll());
}
void writeFile(const QString &filename, const QString &content)
{
    QFile file(filename);
    file.open(QIODevice::WriteOnly);
    file.write(content.toUtf8());
}
}

void TestXmlProjectRW_sV::slotTestSnapSetting()
{
    XmlProjectRW_sV rw;
    const QString filename = QString("%1/xprSnap.sVproj").arg(QDir::tempPath());

    QVERIFY(m_project->preferences()->snapToFrames());
    m_project->preferences()->snapToFrames() = false;
    m_project->preferences()->imagesSkipExisting() = true;
    rw.saveProject(m_project, filename);
    Project_sV *loaded = rw.loadProject(filename);
    QVERIFY(!loaded->preferences()->snapToFrames());
    QVERIFY(loaded->preferences()->imagesSkipExisting());
    delete loaded;

    // Projects without the setting (older versions) snap
    QString content = readFile(filename);
    content.remove(QRegularExpression("<snapToFrames[^>]*/>"));
    content.remove(QRegularExpression("<imagesSkipExisting[^>]*/>"));
    QVERIFY(!content.contains("snapToFrames"));
    writeFile(filename, content);
    loaded = rw.loadProject(filename);
    QVERIFY(loaded->preferences()->snapToFrames());
    QVERIFY(!loaded->preferences()->imagesSkipExisting());
    delete loaded;
}

void TestXmlProjectRW_sV::slotTestPrecision()
{
    XmlProjectRW_sV rw;
    const QString filename = QString("%1/xprPrecision.sVproj").arg(QDir::tempPath());
    // Output frame 7 at 29.97 fps, source frame 123 at 30 fps
    const qreal x = 7 * 1001 / 30000.0;
    const qreal y = 123 / 30.0;
    m_project->nodes()->add(Node_sV(x, y));
    m_project->tags()->append(Tag_sV(x, "tag", TagAxis_Output));
    rw.saveProject(m_project, filename);
    Project_sV *loaded = rw.loadProject(filename);
    QCOMPARE(loaded->nodes()->size(), 3);
    QVERIFY(qAbs(loaded->nodes()->at(1).x() - x) < 1e-12);
    QVERIFY(qAbs(loaded->nodes()->at(1).y() - y) < 1e-12);
    QVERIFY(qAbs(loaded->tags()->at(0).time() - x) < 1e-12);
    delete loaded;
}

void TestXmlProjectRW_sV::slotTestInvalidFps()
{
    XmlProjectRW_sV rw;
    const QString filename = QString("%1/xprFps.sVproj").arg(QDir::tempPath());
    rw.saveProject(m_project, filename);
    QString content = readFile(filename);
    content.replace(QRegularExpression("<renderFPS fps=\"[^\"]*\""), "<renderFPS fps=\"25\"");
    writeFile(filename, content);
    try {
        Project_sV *loaded = rw.loadProject(filename);
        delete loaded;
        QFAIL("An invalid frame rate must not load");
    } catch (Error_sV &err) {
        QVERIFY2(err.message().contains("renderFPS") && err.message().contains("\"25\""),
                 qPrintable(err.message()));
    }
}

void TestXmlProjectRW_sV::cleanup()
{
    delete m_project;
}
