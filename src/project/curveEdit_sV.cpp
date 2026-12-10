/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "curveEdit_sV.h"
#include "project_sV.h"

namespace {

bool sameNode(const Node_sV &a, const Node_sV &b)
{
    return a.xUnmoved() == b.xUnmoved() && a.yUnmoved() == b.yUnmoved()
            && QPointF(a.leftNodeHandle()) == QPointF(b.leftNodeHandle())
            && QPointF(a.rightNodeHandle()) == QPointF(b.rightNodeHandle())
            && a.leftCurveType() == b.leftCurveType()
            && a.rightCurveType() == b.rightCurveType()
            && a.shutterFunctionID() == b.shutterFunctionID();
}

bool sameTag(const Tag_sV &a, const Tag_sV &b)
{
    return a.time() == b.time() && a.axis() == b.axis() && a.description() == b.description();
}

}

bool CurveState_sV::sameAs(const CurveState_sV &other) const
{
    if (nodes.size() != other.nodes.size() || tags.size() != other.tags.size()) {
        return false;
    }
    for (int i = 0; i < nodes.size(); i++) {
        if (!sameNode(nodes.at(i), other.nodes.at(i))) {
            return false;
        }
    }
    for (int i = 0; i < tags.size(); i++) {
        if (!sameTag(tags.at(i), other.tags.at(i))) {
            return false;
        }
    }
    return true;
}

CurveEditCommand_sV::CurveEditCommand_sV(Project_sV *project, const QString &text,
                                         const CurveState_sV &before, const CurveState_sV &after) :
    QUndoCommand(text),
    m_project(project),
    m_before(before),
    m_after(after),
    m_applied(true)
{
}

void CurveEditCommand_sV::undo()
{
    m_project->restoreCurveState(m_before);
    m_applied = false;
}

void CurveEditCommand_sV::redo()
{
    if (m_applied) {
        // Pushed after the edit was made
        return;
    }
    m_project->restoreCurveState(m_after);
    m_applied = true;
}
