// SPDX-License-Identifier: LGPL-2.0-or-later

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "httpstub.h"
#include "wifiplugin.h"

struct FakeService {
    QDBusObjectPath path;
    QVariantMap properties;
};
Q_DECLARE_METATYPE(FakeService)

QDBusArgument& operator<<(QDBusArgument& argument, const FakeService& service)
{
    argument.beginStructure();
    argument << service.path << service.properties;
    argument.endStructure();
    return argument;
}

const QDBusArgument& operator>>(const QDBusArgument& argument, FakeService& service)
{
    argument.beginStructure();
    argument >> service.path >> service.properties;
    argument.endStructure();
    return argument;
}

// net.connman.Manager with one Wi-Fi and one wired service
class FakeConnman : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "net.connman.Manager")
public slots:
    QList<FakeService> GetServices()
    {
        const QVariantMap wifi {
            { "Type", "wifi" },
            { "Name", "Home" },
            { "BSSID", "01:23:45:67:89:ab" },
            { "Strength", 55 },
        };
        const QVariantMap ethernet { { "Type", "ethernet" }, { "Name", "Wired" } };
        return { { QDBusObjectPath("/net/connman/service/wifi_1"), wifi },
            { QDBusObjectPath("/net/connman/service/ethernet_1"), ethernet } };
    }
};

class TestWifiPlugin : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void activeProviderQueries();
    void accessPoint();
    void skippedServices_data();
    void skippedServices();
};

// Run by dbus-run-session: the session bus stands in for the system bus
void TestWifiPlugin::initTestCase()
{
    qputenv("DBUS_SYSTEM_BUS_ADDRESS", qgetenv("DBUS_SESSION_BUS_ADDRESS"));
    qDBusRegisterMetaType<FakeService>();
    qDBusRegisterMetaType<QList<FakeService>>();
}

void TestWifiPlugin::activeProviderQueries()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    QVERIFY2(bus.isConnected(), "no D-Bus; run the test with dbus-run-session");
    FakeConnman connman;
    QVERIFY(bus.registerObject("/", &connman, QDBusConnection::ExportAllSlots));
    QVERIFY(bus.registerService("net.connman"));

    HttpStub stub("200 OK", R"({"location": {"lat": 49.19, "lng": 16.61}, "accuracy": 40.0})");
    QTemporaryDir dir;
    QSaveFile settings(dir.filePath("location.conf"));
    QVERIFY(settings.open(QIODevice::WriteOnly));
    settings.write("[location]\nonline\\url=" + stub.url("/v1/geolocate").toUtf8() + "\n");
    QVERIFY(settings.commit());
    qputenv("LOCATIOND_SETTINGS_FILE", dir.filePath("location.conf").toLocal8Bit());

    WifiProvider provider;
    QSignalSpy positionSpy(&provider, &ILocationProvider::positionUpdated);
    provider.setActive(true);

    QVERIFY(positionSpy.wait());
    const QJsonArray wifis
        = QJsonDocument::fromJson(stub.requestBody).object().value("wifiAccessPoints").toArray();
    QCOMPARE(wifis.size(), 1);
    QCOMPARE(wifis.at(0).toObject().value("macAddress").toString(), QStringLiteral("01:23:45:67:89:ab"));
    QVERIFY(provider.isAvailable());
    QCOMPARE(provider.coordinate(), QGeoCoordinate(49.19, 16.61));

    bus.unregisterService("net.connman");
    bus.unregisterObject("/");
}

void TestWifiPlugin::accessPoint()
{
    const QVariantMap service {
        { QStringLiteral("Type"), QStringLiteral("wifi") },
        { QStringLiteral("Name"), QStringLiteral("Home") },
        { QStringLiteral("BSSID"), QStringLiteral("01:23:45:67:89:AB") },
        { QStringLiteral("Strength"), 55 },
        { QStringLiteral("Frequency"), 2437 },
    };
    WifiAccessPoint accessPoint;
    QVERIFY(WifiProvider::accessPointFromService(service, accessPoint));

    const QJsonObject request = WifiProvider::request({ accessPoint });
    const QJsonObject wifi = request.value(QStringLiteral("wifiAccessPoints")).toArray().at(0).toObject();
    QCOMPARE(wifi.value(QStringLiteral("macAddress")).toString(), QStringLiteral("01:23:45:67:89:ab"));
    QCOMPARE(wifi.value(QStringLiteral("signalStrength")).toInt(), -65);
    QCOMPARE(wifi.value(QStringLiteral("frequency")).toInt(), 2437);
    QCOMPARE(request.value(QStringLiteral("considerIp")).toBool(true), false);
}

void TestWifiPlugin::skippedServices_data()
{
    QTest::addColumn<QVariantMap>("service");
    QTest::newRow("no BSSID") << QVariantMap { { "Type", "wifi" }, { "Name", "Home" }, { "Strength", 55 } };
    QTest::newRow("ethernet") << QVariantMap { { "Type", "ethernet" }, { "BSSID", "01:23:45:67:89:ab" } };
    QTest::newRow("_nomap") << QVariantMap { { "Type", "wifi" }, { "Name", "Home_nomap" },
        { "BSSID", "01:23:45:67:89:ab" } };
}

void TestWifiPlugin::skippedServices()
{
    QFETCH(QVariantMap, service);
    WifiAccessPoint accessPoint;
    QVERIFY(!WifiProvider::accessPointFromService(service, accessPoint));
}

QTEST_GUILESS_MAIN(TestWifiPlugin)
#include "test_wifiplugin.moc"
