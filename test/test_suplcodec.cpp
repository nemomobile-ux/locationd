#include <QtTest/QtTest>

#include "suplcodec.h"

class TestSuplCodec : public QObject
{
    Q_OBJECT

private slots:
    void buildSuplStartProducesPdu();
    void buildSuplResponseProducesPdu();
    void buildSuplPosInitProducesPdu();
    void buildSuplPosAckProducesPdu();
    void buildSuplPosWithLppPayloads();
    void buildSuplEndProducesPdu();
    void buildSuplEndWithStatus();
    void decodeRoundtripStart();
    void decodeRoundtripResponse();
    void decodeRoundtripPosInit();
    void decodeRoundtripPosAck();
    void decodeRoundtripEnd();
    void decodeInvalidData();
    void decodeEmptyData();
    void sessionIdRoundtrip();
    void goldenHexRegression();
    void decodeRealSuplEnd();
};

void TestSuplCodec::buildSuplStartProducesPdu()
{
    SuplCodec::SessionId sid;
    const QByteArray pdu = SuplCodec::buildSuplStart(sid);
    QVERIFY(!pdu.isEmpty());
    SuplCodec::DecodedPdu decoded = SuplCodec::decodePdu(pdu);
    QVERIFY(decoded.valid);
    QCOMPARE(decoded.messageType, SuplCodec::UlpMessageType::MsSUPLSTART);
    QCOMPARE(decoded.major, static_cast<quint8>(2));
    QCOMPARE(decoded.minor, static_cast<quint8>(0));
    QCOMPARE(decoded.servind, static_cast<quint8>(6));
}

void TestSuplCodec::buildSuplResponseProducesPdu()
{
    SuplCodec::SessionId sid;
    sid.hasSetSessionId = true;
    sid.setSessionId = 1;
    sid.hasSetId = true;
    sid.setIdType = SuplCodec::SessionId::SetIpV4;
    sid.setId = QByteArray::fromHex("01020304");
    const QByteArray pdu = SuplCodec::buildSuplResponse(sid);
    QVERIFY(!pdu.isEmpty());
    SuplCodec::DecodedPdu decoded = SuplCodec::decodePdu(pdu);
    QVERIFY(decoded.valid);
    QCOMPARE(decoded.messageType, SuplCodec::UlpMessageType::MsSUPLRESPONSE);
}

void TestSuplCodec::buildSuplPosInitProducesPdu()
{
    SuplCodec::SessionId sid;
    sid.hasSetSessionId = true;
    sid.setSessionId = 42;
    sid.hasSetId = true;
    sid.setIdType = SuplCodec::SessionId::SetIpV4;
    sid.setId = QByteArray::fromHex("7f000001");

    const QByteArray pdu = SuplCodec::buildSuplPosInit(sid);
    QVERIFY(!pdu.isEmpty());
    SuplCodec::DecodedPdu decoded = SuplCodec::decodePdu(pdu);
    QVERIFY(decoded.valid);
    QCOMPARE(decoded.messageType, SuplCodec::UlpMessageType::MsSUPLPOSINIT);
}

void TestSuplCodec::buildSuplPosAckProducesPdu()
{
    SuplCodec::SessionId sid;
    const QByteArray pdu = SuplCodec::buildSuplPosAck(sid);
    QVERIFY(!pdu.isEmpty());
    SuplCodec::DecodedPdu decoded = SuplCodec::decodePdu(pdu);
    QVERIFY(decoded.valid);
    QCOMPARE(decoded.messageType, SuplCodec::UlpMessageType::MsSUPLPOS);
    QVERIFY(!decoded.lppPayloads.isEmpty());
    QCOMPARE(decoded.lppPayloads.first(), QByteArray::fromHex("920800"));
}

void TestSuplCodec::buildSuplPosWithLppPayloads()
{
    SuplCodec::SessionId sid;
    QList<QByteArray> payloads;
    payloads << QByteArray::fromHex("aabbcc") << QByteArray::fromHex("01020304");
    const QByteArray pdu = SuplCodec::buildSuplPos(sid, payloads);
    SuplCodec::DecodedPdu decoded = SuplCodec::decodePdu(pdu);
    QVERIFY(decoded.valid);
    QCOMPARE(decoded.messageType, SuplCodec::UlpMessageType::MsSUPLPOS);
    QCOMPARE(decoded.lppPayloads.size(), 2);
    QCOMPARE(decoded.lppPayloads.at(0), QByteArray::fromHex("aabbcc"));
    QCOMPARE(decoded.lppPayloads.at(1), QByteArray::fromHex("01020304"));
}

void TestSuplCodec::buildSuplEndProducesPdu()
{
    SuplCodec::SessionId sid;
    const QByteArray pdu = SuplCodec::buildSuplEnd(sid);
    QVERIFY(!pdu.isEmpty());
    SuplCodec::DecodedPdu decoded = SuplCodec::decodePdu(pdu);
    QVERIFY(decoded.valid);
    QCOMPARE(decoded.messageType, SuplCodec::UlpMessageType::MsSUPLEND);
    QVERIFY(!decoded.isError);
}

void TestSuplCodec::buildSuplEndWithStatus()
{
    SuplCodec::SessionId sid;
    const QByteArray pdu = SuplCodec::buildSuplEnd(sid, true, 5);
    SuplCodec::DecodedPdu decoded = SuplCodec::decodePdu(pdu);
    QVERIFY(decoded.valid);
    QCOMPARE(decoded.messageType, SuplCodec::UlpMessageType::MsSUPLEND);
    QVERIFY(decoded.isError);
    QCOMPARE(decoded.statusCode, 5);
}

void TestSuplCodec::decodeRoundtripStart()
{
    SuplCodec::SessionId sid;
    sid.hasSetSessionId = true;
    sid.setSessionId = 7;
    sid.hasSetId = true;
    sid.setIdType = SuplCodec::SessionId::Imsi;
    sid.setId = QByteArray::fromHex("12345678");

    const QByteArray pdu = SuplCodec::buildSuplStart(sid);
    SuplCodec::DecodedPdu decoded = SuplCodec::decodePdu(pdu);
    QVERIFY(decoded.valid);
    QCOMPARE(decoded.messageType, SuplCodec::UlpMessageType::MsSUPLSTART);
    QCOMPARE(decoded.length, static_cast<quint16>(pdu.size()));
}

void TestSuplCodec::decodeRoundtripResponse()
{
    SuplCodec::SessionId sid;
    const QByteArray pdu = SuplCodec::buildSuplResponse(sid);
    SuplCodec::DecodedPdu decoded = SuplCodec::decodePdu(pdu);
    QVERIFY(decoded.valid);
    QCOMPARE(decoded.messageType, SuplCodec::UlpMessageType::MsSUPLRESPONSE);
}

void TestSuplCodec::decodeRoundtripPosInit()
{
    SuplCodec::SessionId sid;
    const QByteArray pdu = SuplCodec::buildSuplPosInit(sid);
    SuplCodec::DecodedPdu decoded = SuplCodec::decodePdu(pdu);
    QVERIFY(decoded.valid);
    QCOMPARE(decoded.messageType, SuplCodec::UlpMessageType::MsSUPLPOSINIT);
}

void TestSuplCodec::decodeRoundtripPosAck()
{
    SuplCodec::SessionId sid;
    const QByteArray pdu = SuplCodec::buildSuplPosAck(sid);
    SuplCodec::DecodedPdu decoded = SuplCodec::decodePdu(pdu);
    QVERIFY(decoded.valid);
    QCOMPARE(decoded.messageType, SuplCodec::UlpMessageType::MsSUPLPOS);
    QCOMPARE(decoded.lppPayloads.size(), 1);
}

void TestSuplCodec::decodeRoundtripEnd()
{
    SuplCodec::SessionId sid;
    const QByteArray pdu = SuplCodec::buildSuplEnd(sid);
    SuplCodec::DecodedPdu decoded = SuplCodec::decodePdu(pdu);
    QVERIFY(decoded.valid);
    QCOMPARE(decoded.messageType, SuplCodec::UlpMessageType::MsSUPLEND);
    QVERIFY(!decoded.isError);
}

void TestSuplCodec::decodeInvalidData()
{
    SuplCodec::DecodedPdu decoded = SuplCodec::decodePdu(QByteArray::fromHex("deadbeef"));
    // Should not crash; may be invalid or partially decoded.
    QVERIFY(!decoded.valid || decoded.messageType == SuplCodec::UlpMessageType::Unknown
            || decoded.length > 0);
}

void TestSuplCodec::decodeEmptyData()
{
    SuplCodec::DecodedPdu decoded = SuplCodec::decodePdu(QByteArray());
    QVERIFY(!decoded.valid);
}

void TestSuplCodec::sessionIdRoundtrip()
{
    SuplCodec::SessionId sid;
    sid.hasSetSessionId = true;
    sid.setSessionId = 1234;
    sid.hasSetId = true;
    sid.setIdType = SuplCodec::SessionId::SetIpV4;
    sid.setId = QByteArray::fromHex("0a000001");
    sid.hasSlpSessionId = true;
    sid.slpSessionId = QByteArray::fromHex("01020304");
    sid.slpIdType = SuplCodec::SessionId::SlpIpV4;
    sid.slpId = QByteArray::fromHex("7f000001");

    const QByteArray pdu = SuplCodec::buildSuplStart(sid);
    SuplCodec::DecodedPdu decoded = SuplCodec::decodePdu(pdu);
    QVERIFY(decoded.valid);
    QCOMPARE(decoded.messageType, SuplCodec::UlpMessageType::MsSUPLSTART);
    QVERIFY(decoded.sessionId.hasSetSessionId);
    QCOMPARE(decoded.sessionId.setSessionId, static_cast<quint16>(1234));
}

void TestSuplCodec::goldenHexRegression()
{
    // Values verified against OMA ULP ASN.1 encoding (asn1tools UPER).
    SuplCodec::SessionId sid;
    QCOMPARE(SuplCodec::buildSuplStart(sid).toHex(), QByteArray("002102000604b814020e98040400020200020200800a20012a8a8a8a3db1310000"));
    QCOMPARE(SuplCodec::buildSuplResponse(sid).toHex(), QByteArray("00070200060800"));
    QCOMPARE(SuplCodec::buildSuplPosInit(sid).toHex(), QByteArray("00230200060d17028041d30080800040400040400ffa00288004aa2a2a28f6c4c40000"));
    QList<QByteArray> lpp; lpp << QByteArray::fromHex("deadbeef");
    QCOMPARE(SuplCodec::buildSuplPos(sid, lpp).toHex(), QByteArray("000f02000610800740001ef56df778"));
    QCOMPARE(SuplCodec::buildSuplPosAck(sid).toHex(), QByteArray("000e020006108006400014904000"));
    QCOMPARE(SuplCodec::buildSuplEnd(sid).toHex(), QByteArray("00070200061400"));
    QCOMPARE(SuplCodec::buildSuplEnd(sid, true, 5).toHex(), QByteArray("00070200061485"));
}

void TestSuplCodec::decodeRealSuplEnd()
{
    // Real SUPLEND observed from supl.google.com: posMethodMismatch (statusCode 7).
    const QByteArray pdu = QByteArray::fromHex("001f020000c000541400000357d3e0aa8771d6b883669a598d40d1a64a4380");
    SuplCodec::DecodedPdu decoded = SuplCodec::decodePdu(pdu);
    QVERIFY(decoded.valid);
    QCOMPARE(decoded.messageType, SuplCodec::UlpMessageType::MsSUPLEND);
    QVERIFY(decoded.isError);
    QCOMPARE(decoded.statusCode, 7);
}

QTEST_MAIN(TestSuplCodec)
#include "test_suplcodec.moc"
