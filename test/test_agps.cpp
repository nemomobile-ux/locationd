#include <QSaveFile>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QTextStream>
#include <QtTest/QtTest>

#include "agpsmanager.h"
#include "iagpsassistance.h"
#include "locationsettings.h"
#include "pluginmanager.h"

class MockAgpsSink : public QObject, public IAgpsAssistance {
    Q_OBJECT
    Q_INTERFACES(IAgpsAssistance)
public:
    explicit MockAgpsSink(QObject* parent = nullptr)
        : QObject(parent)
    {
    }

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

class TestAgps : public QObject {
    Q_OBJECT

private slots:
    void init();
    void enabledWithoutConfig();
    void agpsConfWithoutSettingsKeys();
    void settingsOverrideAgpsConf();
    void noRequestWithoutServer();
    void followsSettingsChanges();
    void registersSinkAndInjectsDirect();
    void injectsToRegisteredSinksViaSignal();
    void skipsInternalSink();
    void unregisterSink();
    void rateLimitsRequests();

private:
    void writeFile(const QString& name, const QByteArray& content);

    QTemporaryDir m_dir;
};

void TestAgps::writeFile(const QString& name, const QByteArray& content)
{
    QSaveFile file(m_dir.filePath(name));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(content);
    QVERIFY(file.commit());
}

void TestAgps::init()
{
    QVERIFY(m_dir.isValid());
    QFile::remove(m_dir.filePath(QStringLiteral("agps.conf")));
    QFile::remove(m_dir.filePath(QStringLiteral("location.conf")));
    qputenv("LOCATIOND_AGPS_CONFIG", m_dir.filePath(QStringLiteral("agps.conf")).toLocal8Bit());
    qputenv("LOCATIOND_SETTINGS_FILE", m_dir.filePath(QStringLiteral("location.conf")).toLocal8Bit());
}

void TestAgps::enabledWithoutConfig()
{
    AgpsManager mgr;
    QVERIFY(mgr.isEnabled());
    QVERIFY(mgr.suplClient() != nullptr);
    QCOMPARE(mgr.suplClient()->host(), QString());
}

void TestAgps::agpsConfWithoutSettingsKeys()
{
    writeFile(QStringLiteral("agps.conf"), "enabled=false\nsuplHost=device.example\nsuplPort=7276\n");
    writeFile(QStringLiteral("location.conf"), "[location]\nenabled=true\n");
    LocationSettings settings(m_dir.filePath(QStringLiteral("location.conf")));

    AgpsManager mgr;
    mgr.loadConfig(&settings);
    QVERIFY(!mgr.isEnabled());
    QCOMPARE(mgr.suplClient()->host(), QStringLiteral("device.example"));
    QCOMPARE(mgr.suplClient()->port(), quint16(7276));
    QVERIFY(mgr.suplClient()->useTls());
}

void TestAgps::settingsOverrideAgpsConf()
{
    writeFile(QStringLiteral("agps.conf"), "enabled=false\nsuplHost=device.example\nsuplPort=7276\n");
    writeFile(QStringLiteral("location.conf"),
        "[location]\nagps\\enabled=true\nagps\\host=user.example\nagps\\port=7275\nagps\\tls=false\n");
    LocationSettings settings(m_dir.filePath(QStringLiteral("location.conf")));

    AgpsManager mgr;
    mgr.loadConfig(&settings);
    QVERIFY(mgr.isEnabled());
    QCOMPARE(mgr.suplClient()->host(), QStringLiteral("user.example"));
    QCOMPARE(mgr.suplClient()->port(), quint16(7275));
    QVERIFY(!mgr.suplClient()->useTls());
}

void TestAgps::noRequestWithoutServer()
{
    AgpsManager mgr;
    MockAgpsSink sink;
    mgr.registerSink(&sink);
    QSignalSpy errorSpy(mgr.suplClient(), &SuplClient::errorOccurred);

    mgr.requestAssistance();
    QCOMPARE(errorSpy.count(), 0);
    QCOMPARE(mgr.suplClient()->state(), SuplClient::State::Idle);
}

// The settings UI changes the server while locationd runs
void TestAgps::followsSettingsChanges()
{
    writeFile(QStringLiteral("location.conf"), "[location]\nagps\\host=first.example\n");
    PluginManager manager;
    QCOMPARE(manager.agpsManager()->suplClient()->host(), QStringLiteral("first.example"));

    writeFile(QStringLiteral("location.conf"), "[location]\nagps\\host=second.example\nagps\\enabled=false\n");
    QTRY_COMPARE(manager.agpsManager()->suplClient()->host(), QStringLiteral("second.example"));
    QVERIFY(!manager.agpsManager()->isEnabled());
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
