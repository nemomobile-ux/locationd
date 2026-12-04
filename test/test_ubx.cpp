#include <QtTest/QtTest>

#include "ubxcodec.h"

class TestUbx : public QObject
{
    Q_OBJECT

private slots:
    void buildFrameProducesValidUbx();
    void extractFramesFindsValidFrame();
    void extractFramesIgnoresGarbage();
    void extractFramesHandlesMultipleFrames();
    void buildMgaIniTimeUtcProducesFrame();
};

void TestUbx::buildFrameProducesValidUbx()
{
    const QByteArray payload = QByteArray::fromHex("010203");
    const QByteArray frame = UbxCodec::buildFrame(0x06, 0x01, payload);
    QCOMPARE(frame.size(), 8 + payload.size());
    QCOMPARE(static_cast<quint8>(frame.at(0)), quint8(0xB5));
    QCOMPARE(static_cast<quint8>(frame.at(1)), quint8(0x62));
    QCOMPARE(static_cast<quint8>(frame.at(2)), quint8(0x06));
    QCOMPARE(static_cast<quint8>(frame.at(3)), quint8(0x01));
    QCOMPARE(static_cast<quint8>(frame.at(4)), quint8(0x03));
    QCOMPARE(static_cast<quint8>(frame.at(5)), quint8(0x00));
    QVERIFY(UbxCodec::isUbxFrame(frame));
}

void TestUbx::extractFramesFindsValidFrame()
{
    const QByteArray frame = UbxCodec::buildFrame(0x13, 0x00, QByteArray("abc"));
    const QList<QByteArray> frames = UbxCodec::extractFrames(frame);
    QCOMPARE(frames.size(), 1);
    QCOMPARE(frames.first(), frame);
}

void TestUbx::extractFramesIgnoresGarbage()
{
    QByteArray data = QByteArray("garbage");
    data.append(UbxCodec::buildFrame(0x0A, 0x04, QByteArray::fromHex("deadbeef")));
    data.append("tail");
    const QList<QByteArray> frames = UbxCodec::extractFrames(data);
    QCOMPARE(frames.size(), 1);
    QCOMPARE(frames.first().mid(2, 2), QByteArray::fromHex("0a04"));
}

void TestUbx::extractFramesHandlesMultipleFrames()
{
    QByteArray data;
    data.append(UbxCodec::buildFrame(0x01, 0x02, QByteArray("x")));
    data.append(QByteArray::fromHex("00ff"));
    data.append(UbxCodec::buildFrame(0x03, 0x04, QByteArray("yz")));
    const QList<QByteArray> frames = UbxCodec::extractFrames(data);
    QCOMPARE(frames.size(), 2);
    QCOMPARE(static_cast<quint8>(frames.at(0).at(2)), quint8(0x01));
    QCOMPARE(static_cast<quint8>(frames.at(1).at(2)), quint8(0x03));
}

void TestUbx::buildMgaIniTimeUtcProducesFrame()
{
    const QByteArray frame = UbxCodec::buildMgaIniTimeUtc(QDateTime::fromString(QStringLiteral("2026-12-04T12:34:56Z"), Qt::ISODate));
    QVERIFY(!frame.isEmpty());
    QCOMPARE(static_cast<quint8>(frame.at(2)), quint8(0x13)); // MGA
    QCOMPARE(static_cast<quint8>(frame.at(3)), quint8(0x40)); // INI-TIME_UTC
    QCOMPARE(static_cast<quint8>(frame.at(4)), quint8(24));   // payload length
    QCOMPARE(static_cast<quint8>(frame.at(6 + 0)), quint8(0x10)); // type UTC
    QVERIFY(UbxCodec::isUbxFrame(frame));
}

QTEST_MAIN(TestUbx)
#include "test_ubx.moc"
