/*
This file is part of slowmoVideo.

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef TOOLTIPS_H
#define TOOLTIPS_H

#include <QWidget>

/// Makes the plain-text tool tips of \c parent and its children rich text, so that Qt wraps long ones
inline void wrapToolTips(QWidget *parent)
{
    QList<QWidget*> widgets = parent->findChildren<QWidget*>();
    widgets << parent;
    for (QWidget *w : widgets) {
        const QString tip = w->toolTip();
        if (!tip.isEmpty() && !tip.startsWith('<')) {
            w->setToolTip("<p>" + tip.toHtmlEscaped() + "</p>");
        }
    }
}

#endif // TOOLTIPS_H
