// SPDX-License-Identifier: LGPL-2.0-or-later

#include "geolocateclient.h"

#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>

GeolocateClient::GeolocateClient(QObject* parent)
    : QObject(parent)
{
}

QUrl GeolocateClient::serviceUrl()
{
    QSettings settings(qEnvironmentVariable("LOCATIOND_SETTINGS_FILE", "/var/lib/location/location.conf"),
        QSettings::IniFormat);
    const QVariant url = settings.value(QStringLiteral("location/online/url"),
        QStringLiteral("https://api.beacondb.net/v1/geolocate"));
    return QUrl(url.toString());
}

void GeolocateClient::query(const QJsonObject& request)
{
    QNetworkRequest networkRequest(serviceUrl());
    networkRequest.setTransferTimeout(30000);
    networkRequest.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    // beaconDB asks every client to name itself
    networkRequest.setHeader(QNetworkRequest::UserAgentHeader,
        QStringLiteral("locationd (+https://github.com/nemomobile-ux/locationd)"));

    QNetworkReply* reply = m_manager.post(networkRequest, QJsonDocument(request).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit failed(reply->errorString());
            return;
        }

        const QJsonObject response = QJsonDocument::fromJson(reply->readAll()).object();
        const QJsonObject location = response.value(QStringLiteral("location")).toObject();
        const QGeoCoordinate coordinate(location.value(QStringLiteral("lat")).toDouble(qQNaN()),
            location.value(QStringLiteral("lng")).toDouble(qQNaN()));
        if (!coordinate.isValid()) {
            emit failed(QStringLiteral("no location in the response"));
            return;
        }
        emit positionReceived(coordinate, response.value(QStringLiteral("accuracy")).toDouble());
    });
}
