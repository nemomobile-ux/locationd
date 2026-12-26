// SPDX-License-Identifier: LGPL-2.0-or-later

#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "geoipplugin.h"
#include "httpstub.h"

class TestGeoIPPlugin : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void asksGeolocateService();
    void noRequestWhileInactive();
};

// Run by dbus-run-session: the session bus stands in for the system bus
void TestGeoIPPlugin::initTestCase()
{
    qputenv("DBUS_SYSTEM_BUS_ADDRESS", qgetenv("DBUS_SESSION_BUS_ADDRESS"));
}

void TestGeoIPPlugin::asksGeolocateService()
{
    HttpStub stub("200 OK", R"({"location": {"lat": 50.08, "lng": 14.42}, "accuracy": 25000.0})");
    QTemporaryDir dir;
    QSaveFile settings(dir.filePath("location.conf"));
    QVERIFY(settings.open(QIODevice::WriteOnly));
    settings.write("[location]\nonline\\url=" + stub.url("/v1/geolocate").toUtf8() + "\n");
    QVERIFY(settings.commit());
    qputenv("LOCATIOND_SETTINGS_FILE", dir.filePath("location.conf").toLocal8Bit());

    GeoIPProvider provider;
    QSignalSpy positionSpy(&provider, &ILocationProvider::positionUpdated);
    provider.setActive(true);

    QVERIFY(positionSpy.wait());
    QVERIFY(stub.head.startsWith("POST /v1/geolocate HTTP/1.1"));
    QCOMPARE(QJsonDocument::fromJson(stub.requestBody).object().value("considerIp").toBool(), true);
    QCOMPARE(provider.coordinate().latitude(), 50.08);
    QCOMPARE(provider.coordinate().longitude(), 14.42);
    QCOMPARE(provider.accuracy().horizontal(), 25000.0);
}

void TestGeoIPPlugin::noRequestWhileInactive()
{
    HttpStub stub("200 OK", R"({"location": {"lat": 50.08, "lng": 14.42}, "accuracy": 25000.0})");
    QTemporaryDir dir;
    QSaveFile settings(dir.filePath("location.conf"));
    QVERIFY(settings.open(QIODevice::WriteOnly));
    settings.write("[location]\nonline\\url=" + stub.url("/v1/geolocate").toUtf8() + "\n");
    QVERIFY(settings.commit());
    qputenv("LOCATIOND_SETTINGS_FILE", dir.filePath("location.conf").toLocal8Bit());

    GeoIPProvider provider;
    QSignalSpy positionSpy(&provider, &ILocationProvider::positionUpdated);
    provider.requestLocationUpdate();
    QVERIFY(!positionSpy.wait(500));
    QCOMPARE(stub.requests, 0);
}

QTEST_GUILESS_MAIN(TestGeoIPPlugin)
#include "test_geoipplugin.moc"
