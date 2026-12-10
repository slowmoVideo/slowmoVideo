#ifndef TESTRECENTPROJECTS_SV_H
#define TESTRECENTPROJECTS_SV_H

#include <QObject>
#include <QtTest/QtTest>

class TestRecentProjects_sV : public QObject
{
    Q_OBJECT
private slots:
    void slotTestOrder();
    void slotTestLimit();
    void slotTestCleanedPaths();
    void slotTestRemoveAndClear();
    void slotTestStored();
};

#endif // TESTRECENTPROJECTS_SV_H
