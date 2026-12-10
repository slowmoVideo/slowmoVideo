/*
This file is part of slowmoVideo.
Copyright (C) 2026  Simon A. Eugster (Granjow)  <simon.eu@gmail.com>

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef CURVEEDIT_SV_H
#define CURVEEDIT_SV_H

#include "node_sV.h"
#include "tag_sV.h"

#include <QList>
#include <QUndoCommand>

class Project_sV;

/**
  \brief Everything an undo step restores: the nodes (with handles, curve types and
  shutter functions) and the tags.

  Render settings, preferences, the view and the selection are not part of it.
  The selection is stored with the nodes but ignored when comparing.
  */
struct CurveState_sV
{
    QList<Node_sV> nodes;
    QList<Tag_sV> tags;

    /// True if both states describe the same curve and tags (selection is ignored).
    bool sameAs(const CurveState_sV &other) const;
};

/**
  \brief Undo step for an edit of the curve or the tags.

  Stores the state before and after the edit. The edit has already been applied
  when the command is pushed, so the first redo() does nothing.
  */
class CurveEditCommand_sV : public QUndoCommand
{
public:
    CurveEditCommand_sV(Project_sV *project, const QString &text,
                        const CurveState_sV &before, const CurveState_sV &after);

    void undo() override;
    void redo() override;

private:
    Project_sV *m_project;
    CurveState_sV m_before;
    CurveState_sV m_after;
    bool m_applied;
};

#endif // CURVEEDIT_SV_H
