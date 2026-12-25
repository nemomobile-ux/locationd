#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QSslCertificate>
#include <QSslConfiguration>
#include <QSslKey>
#include <QSslServer>
#include <QSslSocket>
#include <QtTest/QtTest>

#include "suplclient.h"
#include "suplcodec.h"

class TestSuplTls : public QObject {
    Q_OBJECT

private slots:
    void fullFlowOverTls();
};

static SuplCodec::DecodedPdu readPdu(QSslSocket* socket, QByteArray& buffer, int timeoutMs = 5000)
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

void TestSuplTls::fullFlowOverTls()
{
    const QString certPath = QStringLiteral(SUPL_TLS_DIR "/cert.pem");
    QFile certFile(certPath);
    QFile keyFile(QStringLiteral(SUPL_TLS_DIR "/key.pem"));
    QVERIFY(certFile.open(QIODevice::ReadOnly));
    QVERIFY(keyFile.open(QIODevice::ReadOnly));
    const QSslCertificate cert(&certFile);
    const QSslKey key(&keyFile, QSsl::Rsa);
    certFile.close();
    keyFile.close();
    QVERIFY(!cert.isNull());
    QVERIFY(!key.isNull());

    QSslServer server;
    QSslConfiguration sslConfig = server.sslConfiguration();
    sslConfig.setLocalCertificate(cert);
    sslConfig.setPrivateKey(key);
    server.setSslConfiguration(sslConfig);
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));
    const quint16 port = server.serverPort();

    SuplClient client;
    client.setServer(QStringLiteral("127.0.0.1"), port, true);
    client.setCaCertificatesPath(certPath);

    QSignalSpy assistanceSpy(&client, &SuplClient::assistanceDataReady);
    QSignalSpy errorSpy(&client, &SuplClient::errorOccurred);
    QSignalSpy pendingSpy(&server, &QSslServer::pendingConnectionAvailable);

    client.requestAssistance();

    QVERIFY(pendingSpy.wait(5000));
    QSslSocket* socket = qobject_cast<QSslSocket*>(server.nextPendingConnection());
    QVERIFY(socket);
    if (!socket->isEncrypted())
        QVERIFY(socket->waitForEncrypted(5000));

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
    lpp << QByteArray::fromHex("cafebabe");
    socket->write(SuplCodec::buildSuplPos(sid, lpp));
    socket->flush();
    QCoreApplication::processEvents();

    SuplCodec::DecodedPdu ack = readPdu(socket, buffer);
    QVERIFY(ack.valid);

    socket->write(SuplCodec::buildSuplEnd(sid));
    socket->flush();
    QCoreApplication::processEvents();

    QTRY_VERIFY_WITH_TIMEOUT(!assistanceSpy.isEmpty(), 5000);
    QCOMPARE(assistanceSpy.first().first().toByteArray(), QByteArray::fromHex("cafebabe"));
    QVERIFY(errorSpy.isEmpty());

    socket->close();
    server.close();
}

QTEST_MAIN(TestSuplTls)
#include "test_supl_tls.moc"
