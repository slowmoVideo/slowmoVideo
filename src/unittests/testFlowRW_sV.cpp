#include "testFlowRW_sV.h"

#include <QDebug>
#include <string>
#include <flowField_sV.h>
#include <flowRW_sV.h>

#include <QFile>
#include <QTemporaryDir>
#include <cmath>
#include <memory>

namespace {
std::unique_ptr<FlowField_sV> testField(int width, int height)
{
    std::unique_ptr<FlowField_sV> field(new FlowField_sV(width, height));
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            field->setX(x, y, 0.37f * x - 0.11f * y - 20);
            field->setY(x, y, std::sin(0.1f * x) * 30 + 0.001f * y);
        }
    }
    return field;
}

QString loadError(const QString &file)
{
    try {
        delete FlowRW_sV::load(file.toStdString());
    } catch (FlowRW_sV::FlowRWError &err) {
        return QString::fromStdString(err.what());
    }
    return QString();
}
}

void TestFlowRW_sV::testWriteAndRead()
{
    const std::string filename("/tmp/unittestFlowField_sV.sVflow");

    const int width = 3;
    const int height = 2;
    FlowField_sV *field = new FlowField_sV(width, height);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            field->setX(x, y, x/float(y+1));
            field->setY(x, y, x/float(y+2));
        }
    }
    FlowRW_sV::save(filename, field, 1);

    FlowField_sV *loadedField = FlowRW_sV::load(filename);

    QVERIFY(*field == *loadedField);

    delete field;
    delete loadedField;
}
void TestFlowRW_sV::testWriteAndReadFail()
{
    const std::string filename("/tmp/unittestFlowField_sV.sVflow");

    const int width = 3;
    const int height = 2;
    FlowField_sV *field = new FlowField_sV(width, height);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            field->setX(x, y, x/float(y+1));
            field->setY(x, y, x/float(y+2));
        }
    }
    FlowRW_sV::save(filename, field, 1);



    field->setX(width-1, height-1, -3.1415927);
    FlowField_sV *loadedField = FlowRW_sV::load(filename);

    qDebug() << "Equal? " << (field->x(width-1, height-1) == loadedField->x(width-1, height-1));

    QVERIFY( !( *field == *loadedField ) );

    delete field;
    delete loadedField;
}


void TestFlowRW_sV::testV2RoundTrip()
{
    QTemporaryDir dir;
    const QString file = dir.filePath("v2.sVflow");
    std::unique_ptr<FlowField_sV> field = testField(64, 48);
    FlowRW_sV::save(file.toStdString(), field.get(), 2);
    QVERIFY(!QFile::exists(file + ".part"));
    // Header 32 bytes + 2 bytes per value
    QCOMPARE(QFileInfo(file).size(), qint64(32 + 2 * 2 * 64 * 48));

    const FlowRW_sV::FlowInfo_sV info = FlowRW_sV::readInfo(file.toStdString());
    QVERIFY(info.valid);
    QCOMPARE(int(info.version), 2);
    QCOMPARE(info.width, 64);
    QCOMPARE(info.height, 48);

    std::unique_ptr<FlowField_sV> loaded(FlowRW_sV::load(file.toStdString()));
    QCOMPARE(loaded->width(), 64);
    QCOMPARE(loaded->height(), 48);
    float maxError = 0;
    for (int y = 0; y < 48; y++) {
        for (int x = 0; x < 64; x++) {
            maxError = qMax(maxError, qAbs(loaded->x(x, y) - field->x(x, y)));
            maxError = qMax(maxError, qAbs(loaded->y(x, y) - field->y(x, y)));
        }
    }
    // Half float: 10 bit mantissa, values below 64 px → error ≤ 1/64
    QVERIFY2(maxError <= 1/64.0f, qPrintable(QString::number(maxError)));
}

void TestFlowRW_sV::testV2HalfPrecision()
{
    QTemporaryDir dir;
    const QString file = dir.filePath("values.sVflow");
    const float values[] = { 0.f, -0.f, 1.f, -1.f, 0.5f, 1024.f, 65504.f, 1e-5f, -2.5e-7f, 3.14159f, 1e9f, -1e9f };
    const int n = sizeof(values) / sizeof(values[0]);
    FlowField_sV field(n, 1);
    for (int i = 0; i < n; i++) {
        field.setX(i, 0, values[i]);
        field.setY(i, 0, -values[i]);
    }
    FlowRW_sV::save(file.toStdString(), &field, 2);
    std::unique_ptr<FlowField_sV> loaded(FlowRW_sV::load(file.toStdString()));
    QCOMPARE(loaded->x(0, 0), 0.f);
    QCOMPARE(loaded->x(2, 0), 1.f);
    QCOMPARE(loaded->x(3, 0), -1.f);
    QCOMPARE(loaded->x(4, 0), 0.5f);
    QCOMPARE(loaded->x(5, 0), 1024.f);
    QCOMPARE(loaded->x(6, 0), 65504.f);
    QVERIFY(qAbs(loaded->x(7, 0) - 1e-5f) < 1e-7f);   // subnormal half
    QVERIFY(qAbs(loaded->x(8, 0)) < 1e-6f);
    QVERIFY(qAbs(loaded->x(9, 0) - 3.14159f) < 0.002f);
    QVERIFY(std::isinf(loaded->x(10, 0)) && loaded->x(10, 0) > 0);
    QVERIFY(std::isinf(loaded->x(11, 0)) && loaded->x(11, 0) < 0);
    QCOMPARE(loaded->y(5, 0), -1024.f);
}

void TestFlowRW_sV::testV2Damaged()
{
    QTemporaryDir dir;
    const QString file = dir.filePath("damaged.sVflow");
    std::unique_ptr<FlowField_sV> field = testField(32, 16);
    FlowRW_sV::save(file.toStdString(), field.get(), 2);
    QFile f(file);
    QVERIFY(f.open(QIODevice::ReadWrite));
    f.seek(100);
    const char byte = f.read(1).at(0);
    f.seek(100);
    f.write(QByteArray(1, char(byte ^ 0x5A)));
    f.close();
    const QString error = loadError(file);
    QVERIFY2(error.contains("checksum"), qPrintable(error));
}

void TestFlowRW_sV::testV2Truncated()
{
    QTemporaryDir dir;
    const QString file = dir.filePath("truncated.sVflow");
    std::unique_ptr<FlowField_sV> field = testField(32, 16);
    FlowRW_sV::save(file.toStdString(), field.get(), 2);
    QFile::resize(file, QFileInfo(file).size() - 10);
    QVERIFY2(loadError(file).contains("truncated"), qPrintable(loadError(file)));
    QFile::resize(file, 20);
    QVERIFY(!loadError(file).isEmpty());

    // Version 1 truncated
    FlowRW_sV::save(file.toStdString(), field.get(), 1);
    QFile::resize(file, QFileInfo(file).size() - 10);
    QVERIFY(!loadError(file).isEmpty());

    // Not a flow file, missing file
    QFile text(dir.filePath("text.sVflow"));
    QVERIFY(text.open(QIODevice::WriteOnly));
    text.write("hello, this is not a flow file at all");
    text.close();
    QVERIFY(!loadError(text.fileName()).isEmpty());
    QVERIFY(!loadError(dir.filePath("missing.sVflow")).isEmpty());
}

void TestFlowRW_sV::testDefaultIsV2()
{
    QTemporaryDir dir;
    const QString file = dir.filePath("default.sVflow");
    std::unique_ptr<FlowField_sV> field = testField(8, 8);
    FlowRW_sV::save(file.toStdString(), field.get());
    QCOMPARE(int(FlowRW_sV::readInfo(file.toStdString()).version), 2);
}
