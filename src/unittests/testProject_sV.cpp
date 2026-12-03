#include "testProject_sV.h"

#include "../project/project_sV.h"
#include "../project/projectPreferences_sV.h"
#include "../project/renderTask_sV.h"
#include "../project/imagesRenderTarget_sV.h"
#include "../project/exportVideoRenderTarget.h"
#include <QtCore/QTemporaryDir>
#include <QtCore/QDebug>
#include <QUndoStack>

void TestProject_sV::slotTestSnapInFrames()
{
    int framesBefore;
    float pos;
    Fps_sV fps(10, 1);

    pos = Project_sV::snapToFrame(0, false, fps, &framesBefore);
    QVERIFY(pos == 0);
    QVERIFY(framesBefore == 0);

    pos = Project_sV::snapToFrame(0, true, fps, &framesBefore);
    QVERIFY(pos == 0);
    QVERIFY(framesBefore == 0);

    pos = Project_sV::snapToFrame(0.49, false, fps, &framesBefore);
    QVERIFY(pos == (float).4);
    QVERIFY(framesBefore == 4);

    pos = Project_sV::snapToFrame(0.49, true, fps, &framesBefore);
    QVERIFY(pos == (float).5);
    QVERIFY(framesBefore == 5);
}

void TestProject_sV::init()
{
    m_project = new Project_sV();
    m_project->nodes()->add(Node_sV(1,42));
    m_project->nodes()->add(Node_sV(5,21));
    m_project->tags()->append(Tag_sV(4.5, "sourceLabel", TagAxis_Source));
    m_project->tags()->append(Tag_sV(2.5, "outputLabel", TagAxis_Output));
    m_fps = new Fps_sV(10, 1);
}
void TestProject_sV::cleanup()
{
    delete m_project;
    delete m_fps;
}

void TestProject_sV::slotTestTimeExpressions()
{
    Project_sV project;
    project.nodes()->add(Node_sV(1, 42));
    Fps_sV fps(10, 1);
    try {
        project.toOutTime(0, fps);
        QVERIFY(false);
    } catch (Error_sV &err) {}

    project.nodes()->add(Node_sV(5, 21));
    QVERIFY(qreal(1) == project.toOutTime("1", fps));
    QVERIFY(qreal(1) == project.toOutTime("-1", fps));
    QVERIFY(qreal(5) == project.toOutTime("55", fps));
    QVERIFY(qreal(4.5) == project.toOutTime("4.5", fps));
}

void TestProject_sV::slotTestPercentageExpressions()
{
    QVERIFY(qreal(3) == m_project->toOutTime("p:50%", *m_fps));
    try {
        m_project->toOutTime("p:101%", *m_fps);
        QVERIFY(false);
    } catch (Error_sV &err) {}
}

void TestProject_sV::slotTestLabelExpressions()
{
    QVERIFY(qreal(2.5) == m_project->toOutTime("l:outputLabel", *m_fps));
    try {
        m_project->toOutTime("l:sourceLabel", *m_fps);
        QVERIFY(false);
    } catch (Error_sV &err) {}
}

void TestProject_sV::slotTsetPositionExpressions()
{
    QVERIFY(m_project->nodes()->startTime() == m_project->toOutTime(":start", *m_fps));
    QVERIFY(m_project->nodes()->endTime() == m_project->toOutTime(":end", *m_fps));
}

void TestProject_sV::slotTestUndo()
{
    QUndoStack *stack = m_project->undoStack();
    QCOMPARE(stack->count(), 0);
    stack->setClean();
    const CurveState_sV original = m_project->curveState();
    QSignalSpy restored(m_project, SIGNAL(curveRestored()));

    // Nothing changed: no undo step
    QVERIFY(!m_project->pushCurveEdit("Nothing", original));
    // Selection alone is not an undo step
    m_project->nodes()->select(&m_project->nodes()->at(0));
    QVERIFY(!m_project->pushCurveEdit("Select", original));

    CurveState_sV before = m_project->curveState();
    m_project->nodes()->add(Node_sV(3, 30));
    QVERIFY(m_project->pushCurveEdit("Add node", before));
    QCOMPARE(stack->count(), 1);
    QCOMPARE(stack->undoText(), QString("Add node"));
    QVERIFY(!stack->isClean());

    before = m_project->curveState();
    m_project->tags()->append(Tag_sV(1.5, "new", TagAxis_Output));
    (*m_project->nodes())[0].setShutterFunctionID("func");
    QVERIFY(m_project->pushCurveEdit("Edit", before));
    const CurveState_sV edited = m_project->curveState();
    stack->setClean();

    stack->undo();
    QVERIFY(m_project->curveState().sameAs(before));
    QVERIFY(!stack->isClean());
    stack->undo();
    QVERIFY(m_project->curveState().sameAs(original));
    QCOMPARE(m_project->nodes()->size(), 2);
    QCOMPARE(m_project->nodes()->segments()->size(), 1);
    stack->redo();
    stack->redo();
    QVERIFY(m_project->curveState().sameAs(edited));
    QVERIFY(stack->isClean());
    QCOMPARE(restored.count(), 4);

    // A new edit after undo replaces the redo steps
    stack->undo();
    before = m_project->curveState();
    m_project->nodes()->setNodePosition(1, 2, 5);
    QVERIFY(m_project->pushCurveEdit("Speed", before));
    QCOMPARE(stack->count(), 2);
    QVERIFY(!stack->canRedo());
}

void TestProject_sV::slotTestSnapshotIsDeepCopy()
{
    // Pointers to nodes and tags taken before a snapshot must still point into the project
    const Node_sV *node = &m_project->nodes()->at(0);
    Tag_sV *tag = &(*m_project->tags())[0];
    m_project->nodes()->select(&m_project->nodes()->at(1));
    const CurveState_sV before = m_project->curveState();
    m_project->nodes()->unselectAll(); // non-const access
    m_project->nodes()->select(node);
    QVERIFY(m_project->nodes()->at(0).selected());
    tag->setDescription("renamed");
    QCOMPARE(m_project->tags()->at(0).description(), QString("renamed"));
    QVERIFY(m_project->pushCurveEdit("Rename tag", before));

    // Undo restores the selection of the restored state
    m_project->undoStack()->undo();
    QVERIFY(!m_project->nodes()->at(0).selected());
    QVERIFY(m_project->nodes()->at(1).selected());
}

namespace {
/// Project with nodes from 1 s to 5 s and an output tag at 2.5 s, saved in a temporary folder
/// with its cache next to it (the video render target creates a folder in the cache)
Project_sV *renderProject(const QTemporaryDir &dir)
{
    Project_sV *project = new Project_sV();
    project->setProjectFilename(dir.filePath("render.sVproj"));
    project->setCacheNextToProject(true);
    project->nodes()->add(Node_sV(1, 42));
    project->nodes()->add(Node_sV(5, 21));
    project->tags()->append(Tag_sV(4.5, "sourceLabel", TagAxis_Source));
    project->tags()->append(Tag_sV(2.5, "outputLabel", TagAxis_Output));
    return project;
}
}

void TestProject_sV::slotTestRenderTaskFromPreferences()
{
    QTemporaryDir dir;
    QScopedPointer<Project_sV> project(renderProject(dir));
    ProjectPreferences_sV *prefs = project->preferences();

    // New projects have no render target until the dialog is accepted: video, full curve
    prefs->renderTarget() = "";
    prefs->videoFilename() = dir.filePath("out.mp4");
    prefs->renderFPS() = Fps_sV(25, 1);
    {
        QScopedPointer<RenderTask_sV> task(RenderTask_sV::fromProjectPreferences(project.data()));
        QVERIFY(dynamic_cast<exportVideoRenderTarget*>(task->renderTarget()) != nullptr);
        QVERIFY(task->timeStart() == 1);
        QVERIFY(task->timeEnd() == 5);
        QVERIFY(task->fps().num == 25 && task->fps().den == 1);
    }

    // Images, time section
    prefs->renderTarget() = "images";
    prefs->imagesOutputDir() = dir.filePath("frames");
    prefs->imagesFilenamePattern() = "f-%1.png";
    prefs->renderSectionMode() = "time";
    prefs->renderStartTime() = "t:2";
    prefs->renderEndTime() = "t:4";
    {
        QScopedPointer<RenderTask_sV> task(RenderTask_sV::fromProjectPreferences(project.data()));
        QVERIFY(dynamic_cast<ImagesRenderTarget_sV*>(task->renderTarget()) != nullptr);
        QVERIFY(task->timeStart() == 2);
        QVERIFY(task->timeEnd() == 4);
    }

    // Tag section; "<End>" (the combo box entry) is the end of the curve
    prefs->renderSectionMode() = "tags";
    prefs->renderStartTag() = "outputLabel";
    prefs->renderEndTag() = "<End>";
    {
        QScopedPointer<RenderTask_sV> task(RenderTask_sV::fromProjectPreferences(project.data()));
        QVERIFY(task->timeStart() == qreal(2.5));
        QVERIFY(task->timeEnd() == 5);
    }
}

void TestProject_sV::slotTestRenderTaskFromInvalidPreferences()
{
    QTemporaryDir dir;
    QScopedPointer<Project_sV> project(renderProject(dir));
    ProjectPreferences_sV *prefs = project->preferences();
    prefs->videoFilename() = dir.filePath("out.mp4");

    auto fails = [&project]() {
        try {
            delete RenderTask_sV::fromProjectPreferences(project.data());
        } catch (Error_sV &) {
            return true;
        }
        return false;
    };

    prefs->renderTarget() = "dvd";
    QVERIFY(fails());

    prefs->renderTarget() = "images";
    prefs->imagesOutputDir() = dir.path();
    prefs->imagesFilenamePattern() = "frame.png";      // no %1
    QVERIFY(fails());
    prefs->imagesFilenamePattern() = "f-%1.png";
    QVERIFY(!fails());

    prefs->renderSectionMode() = "tags";
    prefs->renderStartTag() = "sourceLabel";           // input axis, not output
    prefs->renderEndTag() = "<End>";
    QVERIFY(fails());

    prefs->renderSectionMode() = "time";
    prefs->renderStartTime() = "t:4";
    prefs->renderEndTime() = "t:2";                    // ends before it starts
    QVERIFY(fails());
}
