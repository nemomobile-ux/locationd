// SPDX-License-Identifier: LGPL-2.0-or-later

#ifndef GEOLOCATECLIENT_H
#define GEOLOCATECLIENT_H

#include <QGeoCoordinate>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QUrl>

// Client of an Ichnaea (MLS) compatible geolocate service, beaconDB by default.
// The key "online\url" in the [location] group of the location settings changes the service.
class GeolocateClient : public QObject {
    Q_OBJECT
public:
    explicit GeolocateClient(QObject* parent = nullptr);

    static QUrl serviceUrl();
    void query(const QJsonObject& request);

signals:
    void positionReceived(const QGeoCoordinate& coordinate, double accuracy);
    void failed(const QString& errorString);

private:
    QNetworkAccessManager m_manager;
};

#endif // GEOLOCATECLIENT_H
