// SPDX-License-Identifier: LGPL-2.0-or-later

#include <QJsonDocument>
#include <QSaveFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "geolocateclient.h"
#include "httpstub.h"

class TestGeolocateClient : public QObject {
    Q_OBJECT

private slots:
    void init();
    void beaconDbByDefault();
    void urlFromSettings();
    void serverError();
    void noLocation();

private:
    void setServiceUrl(const QString& url);

    QTemporaryDir m_dir;
};

void TestGeolocateClient::setServiceUrl(const QString& url)
{
    QSaveFile file(m_dir.filePath(QStringLiteral("location.conf")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("[location]\nonline\\url=" + url.toUtf8() + "\n");
    QVERIFY(file.commit());
}

void TestGeolocateClient::init()
{
    QVERIFY(m_dir.isValid());
    QFile::remove(m_dir.filePath(QStringLiteral("location.conf")));
    qputenv("LOCATIOND_SETTINGS_FILE", m_dir.filePath(QStringLiteral("location.conf")).toLocal8Bit());
}

void TestGeolocateClient::beaconDbByDefault()
{
    QCOMPARE(GeolocateClient::serviceUrl(), QUrl(QStringLiteral("https://api.beacondb.net/v1/geolocate")));
}

void TestGeolocateClient::urlFromSettings()
{
    HttpStub stub("200 OK", R"({"location": {"lat": 49.19, "lng": 16.61}, "accuracy": 150.0})");
    setServiceUrl(stub.url(QStringLiteral("/v1/geolocate")));

    GeolocateClient client;
    QSignalSpy positionSpy(&client, &GeolocateClient::positionReceived);
    QJsonObject request;
    request[QStringLiteral("considerIp")] = false;
    client.query(request);

    QVERIFY(positionSpy.wait());
    QVERIFY(stub.head.startsWith("POST /v1/geolocate HTTP/1.1"));
    QVERIFY2(stub.head.toLower().contains("user-agent: locationd"), stub.head.constData());
    QCOMPARE(QJsonDocument::fromJson(stub.requestBody).object(), request);
    QCOMPARE(positionSpy.at(0).at(0).value<QGeoCoordinate>(), QGeoCoordinate(49.19, 16.61));
    QCOMPARE(positionSpy.at(0).at(1).toDouble(), 150.0);
}

void TestGeolocateClient::serverError()
{
    HttpStub stub("404 Not Found", R"({"error": {"code": 404, "message": "Not found"}})");
    setServiceUrl(stub.url(QStringLiteral("/v1/geolocate")));

    GeolocateClient client;
    QSignalSpy positionSpy(&client, &GeolocateClient::positionReceived);
    QSignalSpy failedSpy(&client, &GeolocateClient::failed);
    client.query(QJsonObject());

    QVERIFY(failedSpy.wait());
    QCOMPARE(positionSpy.size(), 0);
}

void TestGeolocateClient::noLocation()
{
    HttpStub stub("200 OK", "{}");
    setServiceUrl(stub.url(QStringLiteral("/v1/geolocate")));

    GeolocateClient client;
    QSignalSpy positionSpy(&client, &GeolocateClient::positionReceived);
    QSignalSpy failedSpy(&client, &GeolocateClient::failed);
    client.query(QJsonObject());

    QVERIFY(failedSpy.wait());
    QCOMPARE(positionSpy.size(), 0);
}

QTEST_GUILESS_MAIN(TestGeolocateClient)
#include "test_geolocateclient.moc"
