#include <QtTest/QtTest>
#include <QTemporaryFile>
#include <QTextStream>

#include "agpsmanager.h"
#include "iagpsassistance.h"

class MockAgpsSink : public QObject, public IAgpsAssistance
{
    Q_OBJECT
    Q_INTERFACES(IAgpsAssistance)
public:
    explicit MockAgpsSink(QObject* parent = nullptr) : QObject(parent) { }

    bool injectAssistanceData(const QByteArray& data) override
    {
        injected.append(data);
        return accept;
    }

    bool handlesSuplInternally() const override { return internal; }

    QList<QByteArray> injected;
    bool accept = true;
    bool internal = false;
};

class TestAgps : public QObject
{
    Q_OBJECT

private slots:
    void agpsManagerDisabledByDefault();
    void registersSinkAndInjectsDirect();
    void injectsToRegisteredSinksViaSignal();
    void skipsInternalSink();
    void unregisterSink();
    void rateLimitsRequests();
};

void TestAgps::agpsManagerDisabledByDefault()
{
    AgpsManager mgr;
    QVERIFY(!mgr.isEnabled());
    QVERIFY(mgr.suplClient() != nullptr);
}

void TestAgps::registersSinkAndInjectsDirect()
{
    MockAgpsSink sink;
    QVERIFY(sink.injectAssistanceData(QByteArray("test")));
    QCOMPARE(sink.injected.size(), 1);
    QCOMPARE(sink.injected.first(), QByteArray("test"));
}

void TestAgps::injectsToRegisteredSinksViaSignal()
{
    AgpsManager mgr;
    MockAgpsSink sink1;
    MockAgpsSink sink2;
    mgr.registerSink(&sink1);
    mgr.registerSink(&sink2);

    emit mgr.suplClient()->assistanceDataReady(QByteArray("payload"), QStringLiteral("lpp"));
    QCOMPARE(sink1.injected.size(), 1);
    QCOMPARE(sink2.injected.size(), 1);
    QCOMPARE(sink1.injected.first(), QByteArray("payload"));
}

void TestAgps::skipsInternalSink()
{
    AgpsManager mgr;
    MockAgpsSink sink;
    sink.internal = true;
    mgr.registerSink(&sink);

    emit mgr.suplClient()->assistanceDataReady(QByteArray("payload"), QStringLiteral("lpp"));
    QCOMPARE(sink.injected.size(), 0);
}

void TestAgps::unregisterSink()
{
    AgpsManager mgr;
    MockAgpsSink sink;
    mgr.registerSink(&sink);
    mgr.unregisterSink(&sink);

    emit mgr.suplClient()->assistanceDataReady(QByteArray("payload"), QStringLiteral("lpp"));
    QCOMPARE(sink.injected.size(), 0);
}

void TestAgps::rateLimitsRequests()
{
    QTemporaryFile cfg;
    QVERIFY(cfg.open());
    QTextStream out(&cfg);
    out << "enabled=true\n";
    out << "suplHost=127.0.0.1\n";
    out << "suplPort=1\n";
    out << "useTls=false\n";
    out << "maxRetries=0\n";
    out << "timeoutMs=200\n";
    out << "minRequestIntervalMs=60000\n";
    out.flush();

    const QByteArray old = qgetenv("LOCATIOND_AGPS_CONFIG");
    qputenv("LOCATIOND_AGPS_CONFIG", cfg.fileName().toLocal8Bit());

    AgpsManager mgr;
    MockAgpsSink sink;
    mgr.registerSink(&sink);

    QSignalSpy stateSpy(mgr.suplClient(), &SuplClient::stateChanged);
    mgr.requestAssistance();
    QTRY_VERIFY_WITH_TIMEOUT(stateSpy.count() >= 1, 1000);
    QTRY_VERIFY_WITH_TIMEOUT(mgr.suplClient()->state() == SuplClient::State::Error
                                 || mgr.suplClient()->state() == SuplClient::State::Idle,
                             2000);
    const int countAfterSettled = stateSpy.count();

    mgr.requestAssistance();
    QTest::qWait(150);
    QCOMPARE(stateSpy.count(), countAfterSettled);

    if (old.isEmpty())
        qunsetenv("LOCATIOND_AGPS_CONFIG");
    else
        qputenv("LOCATIOND_AGPS_CONFIG", old);
}

QTEST_MAIN(TestAgps)
#include "test_agps.moc"
