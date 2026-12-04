#include <QtTest/QtTest>

#include "suplclient.h"

class TestSuplInterop : public QObject
{
    Q_OBJECT

private slots:
    void realServerInterop();
};

void TestSuplInterop::realServerInterop()
{
    const QString host = qEnvironmentVariable("LOCATIOND_SUPL_TEST_HOST");
    if (host.isEmpty())
        QSKIP("Set LOCATIOND_SUPL_TEST_HOST (and optionally LOCATIOND_SUPL_TEST_PORT, LOCATIOND_SUPL_TEST_TLS) to run interop test");

    const quint16 port = static_cast<quint16>(qEnvironmentVariable("LOCATIOND_SUPL_TEST_PORT", "7275").toUInt());
    const bool useTls = qEnvironmentVariable("LOCATIOND_SUPL_TEST_TLS", "1") != "0";
    const QString caPath = qEnvironmentVariable("LOCATIOND_SUPL_TEST_CA");

    SuplClient client;
    client.setServer(host, port, useTls);
    if (!caPath.isEmpty())
        client.setCaCertificatesPath(caPath);

    QSignalSpy assistanceSpy(&client, &SuplClient::assistanceDataReady);
    QSignalSpy errorSpy(&client, &SuplClient::errorOccurred);

    QSignalSpy stateSpy(&client, &SuplClient::stateChanged);
    client.requestAssistance();
    QTRY_VERIFY_WITH_TIMEOUT(!assistanceSpy.isEmpty() || !errorSpy.isEmpty() || client.state() == SuplClient::State::Idle, 30000);

    if (!errorSpy.isEmpty())
        qDebug() << "Interop errors:" << errorSpy;
    qDebug() << "Final state" << (int)client.state() << "assistance" << assistanceSpy.count() << "errors" << errorSpy.count();
    QVERIFY2(!assistanceSpy.isEmpty(), "No assistance data received from SUPL server (check debug logs for SUPLEND status)");
}

QTEST_MAIN(TestSuplInterop)
#include "test_supl_interop.moc"
