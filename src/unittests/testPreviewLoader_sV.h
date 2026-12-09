#ifndef TESTPREVIEWLOADER_SV_H
#define TESTPREVIEWLOADER_SV_H

#include <QObject>
#include <QtTest/QtTest>

class TestPreviewLoader_sV : public QObject
{
    Q_OBJECT
private slots:
    void slotTestLatestWins();
    void slotTestChannels();
    void slotTestMemory();
    void slotTestNotReady();
    void slotTestCancel();
};

#endif // TESTPREVIEWLOADER_SV_H
