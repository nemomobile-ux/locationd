// SPDX-License-Identifier: LGPL-2.0-or-later

#include <QDBusConnection>
#include <QDBusMetaType>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "cellplugin.h"
#include "httpstub.h"

struct FakeModem {
    QDBusObjectPath path;
    QVariantMap properties;
};
Q_DECLARE_METATYPE(FakeModem)

QDBusArgument& operator<<(QDBusArgument& argument, const FakeModem& modem)
{
    argument.beginStructure();
    argument << modem.path << modem.properties;
    argument.endStructure();
    return argument;
}

const QDBusArgument& operator>>(const QDBusArgument& argument, FakeModem& modem)
{
    argument.beginStructure();
    argument >> modem.path >> modem.properties;
    argument.endStructure();
    return argument;
}

class FakeOfonoManager : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.ofono.Manager")
public slots:
    QList<FakeModem> GetModems() { return { { QDBusObjectPath("/modem_0"), QVariantMap() } }; }
};

class FakeNetworkRegistration : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.ofono.NetworkRegistration")
public slots:
    QVariantMap GetProperties()
    {
        return { { "CellId", 12345 }, { "LocationAreaCode", 678 }, { "MobileCountryCode", "230" },
            { "MobileNetworkCode", "03" }, { "Technology", "umts" } };
    }
};

class TestCellPlugin : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void activeProviderQueries();
    void radioType_data();
    void radioType();
    void noCell();
};

// Run by dbus-run-session: the session bus stands in for the system bus
void TestCellPlugin::initTestCase()
{
    qputenv("DBUS_SYSTEM_BUS_ADDRESS", qgetenv("DBUS_SESSION_BUS_ADDRESS"));
    qDBusRegisterMetaType<FakeModem>();
    qDBusRegisterMetaType<QList<FakeModem>>();
}

void TestCellPlugin::activeProviderQueries()
{
    QDBusConnection bus = QDBusConnection::systemBus();
    QVERIFY2(bus.isConnected(), "no D-Bus; run the test with dbus-run-session");
    FakeOfonoManager manager;
    FakeNetworkRegistration registration;
    QVERIFY(bus.registerObject("/", &manager, QDBusConnection::ExportAllSlots));
    QVERIFY(bus.registerObject("/modem_0", &registration, QDBusConnection::ExportAllSlots));
    QVERIFY(bus.registerService("org.ofono"));

    HttpStub stub("200 OK", R"({"location": {"lat": 49.19, "lng": 16.61}, "accuracy": 900.0})");
    QTemporaryDir dir;
    QSaveFile settings(dir.filePath("location.conf"));
    QVERIFY(settings.open(QIODevice::WriteOnly));
    settings.write("[location]\nonline\\url=" + stub.url("/v1/geolocate").toUtf8() + "\n");
    QVERIFY(settings.commit());
    qputenv("LOCATIOND_SETTINGS_FILE", dir.filePath("location.conf").toLocal8Bit());

    CellProvider provider;
    QSignalSpy positionSpy(&provider, &ILocationProvider::positionUpdated);
    provider.setActive(true);

    QVERIFY(positionSpy.wait());
    const QJsonArray towers = QJsonDocument::fromJson(stub.requestBody).object().value("cellTowers").toArray();
    QCOMPARE(towers.size(), 1);
    QCOMPARE(towers.at(0).toObject().value("radioType").toString(), QStringLiteral("wcdma"));
    QVERIFY(provider.isAvailable());
    QVERIFY(provider.hasCellInfo());

    bus.unregisterService("org.ofono");
    bus.unregisterObject("/modem_0");
    bus.unregisterObject("/");
}

void TestCellPlugin::radioType_data()
{
    QTest::addColumn<QString>("technology");
    QTest::addColumn<QString>("radioType");
    QTest::newRow("gsm") << "gsm" << "gsm";
    QTest::newRow("edge") << "edge" << "gsm";
    QTest::newRow("umts") << "umts" << "wcdma";
    QTest::newRow("hspa") << "hspa" << "wcdma";
    QTest::newRow("lte") << "lte" << "lte";
    QTest::newRow("unknown") << "nr" << "";
}

void TestCellPlugin::radioType()
{
    QFETCH(QString, technology);
    QFETCH(QString, radioType);
    const QVariantMap registration {
        { "CellId", 12345 },
        { "LocationAreaCode", 678 },
        { "MobileCountryCode", "230" },
        { "MobileNetworkCode", "03" },
        { "Technology", technology },
    };
    CellTower cell;
    QVERIFY(CellProvider::cellFromRegistration(registration, cell));

    const QJsonObject request = CellProvider::request({ cell });
    const QJsonObject tower = request.value("cellTowers").toArray().at(0).toObject();
    QCOMPARE(tower.value("cellId").toInt(), 12345);
    QCOMPARE(tower.value("locationAreaCode").toInt(), 678);
    QCOMPARE(tower.value("mobileCountryCode").toInt(), 230);
    QCOMPARE(tower.value("mobileNetworkCode").toInt(), 3);
    QCOMPARE(tower.value("radioType").toString(), radioType);
    QCOMPARE(tower.contains("radioType"), !radioType.isEmpty());
    QCOMPARE(request.value("considerIp").toBool(true), false);
}

void TestCellPlugin::noCell()
{
    CellTower cell;
    QVERIFY(!CellProvider::cellFromRegistration({ { "Technology", "lte" } }, cell));
}

QTEST_GUILESS_MAIN(TestCellPlugin)
#include "test_cellplugin.moc"
