#include <QtTest/QtTest>
#include <QCoreApplication>
#include <QDateTime>
#include <QTcpServer>
#include <QTcpSocket>

#include "suplclient.h"
#include "suplcodec.h"

class TestSuplClient : public QObject
{
    Q_OBJECT

private slots:
    void fullFlowOverTcp();
    void errorOnMissingHost();
    void suplEndErrorIsReported();
    void retriesOnTransientFailure();
};

static SuplCodec::DecodedPdu readPdu(QTcpSocket* socket, QByteArray& buffer, int timeoutMs = 3000)
{
    const qint64 deadline = QDateTime::currentMSecsSinceEpoch() + timeoutMs;
    while (QDateTime::currentMSecsSinceEpoch() < deadline) {
        if (socket->bytesAvailable() > 0 || socket->waitForReadyRead(100)) {
            buffer.append(socket->readAll());
            SuplCodec::DecodedPdu pdu = SuplCodec::decodePdu(buffer);
            if (pdu.valid && pdu.length > 0 && buffer.size() >= pdu.length) {
                buffer.remove(0, pdu.length);
                return pdu;
            }
        }
    }
    return SuplCodec::DecodedPdu();
}

void TestSuplClient::fullFlowOverTcp()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));
    const quint16 port = server.serverPort();

    SuplClient client;
    client.setServer(QStringLiteral("127.0.0.1"), port, false);

    QSignalSpy assistanceSpy(&client, &SuplClient::assistanceDataReady);
    QSignalSpy errorSpy(&client, &SuplClient::errorOccurred);

    QSignalSpy newConnSpy(&server, &QTcpServer::newConnection);
    client.requestAssistance();

    QVERIFY(newConnSpy.wait(3000));
    QTcpSocket* socket = server.nextPendingConnection();
    QVERIFY(socket);

    QByteArray buffer;

    SuplCodec::DecodedPdu start = readPdu(socket, buffer);
    QVERIFY(start.valid);
    QCOMPARE(start.messageType, SuplCodec::UlpMessageType::MsSUPLSTART);

    SuplCodec::SessionId sid = start.sessionId;
    sid.hasSlpSessionId = true;
    sid.slpSessionId = QByteArray::fromHex("01020304");
    sid.slpIdType = SuplCodec::SessionId::SlpIpV4;
    sid.slpId = QByteArray::fromHex("7f000001");

    socket->write(SuplCodec::buildSuplResponse(sid));
    socket->flush();
    QCoreApplication::processEvents();

    SuplCodec::DecodedPdu posInit = readPdu(socket, buffer);
    QVERIFY(posInit.valid);
    QCOMPARE(posInit.messageType, SuplCodec::UlpMessageType::MsSUPLPOSINIT);

    QList<QByteArray> lpp;
    lpp << QByteArray::fromHex("deadbeef");
    socket->write(SuplCodec::buildSuplPos(sid, lpp));
    socket->flush();
    QCoreApplication::processEvents();

    SuplCodec::DecodedPdu ack = readPdu(socket, buffer);
    QVERIFY(ack.valid);
    QCOMPARE(ack.messageType, SuplCodec::UlpMessageType::MsSUPLPOS);

    socket->write(SuplCodec::buildSuplEnd(sid));
    socket->flush();
    QCoreApplication::processEvents();

    QTRY_VERIFY_WITH_TIMEOUT(!assistanceSpy.isEmpty(), 3000);
    QCOMPARE(assistanceSpy.first().first().toByteArray(), QByteArray::fromHex("deadbeef"));
    QTRY_COMPARE_WITH_TIMEOUT(client.state(), SuplClient::State::Idle, 3000);
    QVERIFY(errorSpy.isEmpty());

    socket->close();
    server.close();
}

void TestSuplClient::errorOnMissingHost()
{
    SuplClient client;
    QSignalSpy errorSpy(&client, &SuplClient::errorOccurred);
    client.requestAssistance();
    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(client.state(), SuplClient::State::Error);
}

void TestSuplClient::suplEndErrorIsReported()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));
    const quint16 port = server.serverPort();

    SuplClient client;
    client.setServer(QStringLiteral("127.0.0.1"), port, false);
    client.setMaxRetries(0);

    QSignalSpy assistanceSpy(&client, &SuplClient::assistanceDataReady);
    QSignalSpy errorSpy(&client, &SuplClient::errorOccurred);
    QSignalSpy newConnSpy(&server, &QTcpServer::newConnection);
    client.requestAssistance();

    QVERIFY(newConnSpy.wait(3000));
    QTcpSocket* socket = server.nextPendingConnection();
    QVERIFY(socket);

    QByteArray buffer;
    SuplCodec::DecodedPdu start = readPdu(socket, buffer);
    QVERIFY(start.valid);
    QCOMPARE(start.messageType, SuplCodec::UlpMessageType::MsSUPLSTART);

    SuplCodec::SessionId sid = start.sessionId;
    sid.hasSlpSessionId = true;
    sid.slpSessionId = QByteArray::fromHex("01020304");
    sid.slpIdType = SuplCodec::SessionId::SlpIpV4;
    sid.slpId = QByteArray::fromHex("7f000001");

    socket->write(SuplCodec::buildSuplEnd(sid, true, 7));
    socket->flush();

    QTRY_VERIFY_WITH_TIMEOUT(!errorSpy.isEmpty(), 3000);
    QVERIFY(assistanceSpy.isEmpty());
    QCOMPARE(client.state(), SuplClient::State::Error);

    socket->close();
    server.close();
}

void TestSuplClient::retriesOnTransientFailure()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));
    const quint16 port = server.serverPort();

    SuplClient client;
    client.setServer(QStringLiteral("127.0.0.1"), port, false);
    client.setTimeoutMs(3000);
    client.setMaxRetries(1);
    client.setRetryDelayMs(50);

    QSignalSpy assistanceSpy(&client, &SuplClient::assistanceDataReady);
    QSignalSpy errorSpy(&client, &SuplClient::errorOccurred);
    QSignalSpy newConnSpy(&server, &QTcpServer::newConnection);
    client.requestAssistance();

    QVERIFY(newConnSpy.wait(3000));
    QTcpSocket* socket1 = server.nextPendingConnection();
    QVERIFY(socket1);
    QByteArray buffer1;
    SuplCodec::DecodedPdu start1 = readPdu(socket1, buffer1);
    QVERIFY(start1.valid);
    QCOMPARE(start1.messageType, SuplCodec::UlpMessageType::MsSUPLSTART);
    socket1->abort();
    socket1->deleteLater();

    // Retry should reconnect
    QVERIFY(newConnSpy.wait(3000));
    QTcpSocket* socket2 = server.nextPendingConnection();
    QVERIFY(socket2);

    QByteArray buffer2;
    SuplCodec::DecodedPdu start2 = readPdu(socket2, buffer2);
    QVERIFY(start2.valid);
    QCOMPARE(start2.messageType, SuplCodec::UlpMessageType::MsSUPLSTART);

    SuplCodec::SessionId sid = start2.sessionId;
    sid.hasSlpSessionId = true;
    sid.slpSessionId = QByteArray::fromHex("01020304");
    sid.slpIdType = SuplCodec::SessionId::SlpIpV4;
    sid.slpId = QByteArray::fromHex("7f000001");

    socket2->write(SuplCodec::buildSuplResponse(sid));
    socket2->flush();
    QCoreApplication::processEvents();
    SuplCodec::DecodedPdu posInit = readPdu(socket2, buffer2);
    QVERIFY(posInit.valid);
    QCOMPARE(posInit.messageType, SuplCodec::UlpMessageType::MsSUPLPOSINIT);

    QList<QByteArray> lpp;
    lpp << QByteArray::fromHex("aabbccdd");
    socket2->write(SuplCodec::buildSuplPos(sid, lpp));
    socket2->flush();
    QCoreApplication::processEvents();
    SuplCodec::DecodedPdu ack = readPdu(socket2, buffer2);
    QVERIFY(ack.valid);

    socket2->write(SuplCodec::buildSuplEnd(sid));
    socket2->flush();
    QCoreApplication::processEvents();

    QTRY_VERIFY_WITH_TIMEOUT(!assistanceSpy.isEmpty(), 3000);
    QCOMPARE(assistanceSpy.first().first().toByteArray(), QByteArray::fromHex("aabbccdd"));
    QVERIFY(errorSpy.isEmpty());

    socket2->close();
    server.close();
}

QTEST_MAIN(TestSuplClient)
#include "test_suplclient.moc"
