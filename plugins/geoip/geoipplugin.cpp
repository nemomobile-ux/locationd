/*
 * Copyright (C) 2025-2026 Chupligin Sergey <neochapay@gmail.com>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include "geoipplugin.h"
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDebug>
#include <QJsonObject>

GeoIPProvider::GeoIPProvider(QObject* parent)
    : ILocationProvider(parent)
{
    connect(&m_client, &GeolocateClient::positionReceived, this, &GeoIPProvider::handlePosition);
    connect(&m_client, &GeolocateClient::failed, this, [](const QString& errorString) {
        qWarning() << "GeoIPProvider error:" << errorString;
    });

    QNetworkInformation::loadDefaultBackend();
    m_netConfigManager = QNetworkInformation::instance();
    if (m_netConfigManager) {
        connect(m_netConfigManager, &QNetworkInformation::reachabilityChanged,
                this, &GeoIPProvider::queryGeoIP);
    }

    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        qWarning() << "GeoIPProvider: Cannot connect to system bus";
        return;
    }

    QDBusInterface connmanManager("net.connman",
        "/",
        "net.connman.Manager",
        bus);
    if (!connmanManager.isValid()) {
        qWarning() << "GeoIPProvider: ConnMan Manager interface not available";
    } else {
        bus.connect("net.connman",
            "/",
            "net.connman.Manager",
            "PropertyChanged",
            this,
            SLOT(queryGeoIP()));
    }
}

void GeoIPProvider::setActive(bool active)
{
    if (active == m_active) {
        return;
    }
    m_active = active;
    queryGeoIP();
}

void GeoIPProvider::requestLocationUpdate()
{
    queryGeoIP();
}

void GeoIPProvider::queryGeoIP()
{
    // Network changes also call this: no request while location or this provider is off
    if (!m_active) {
        return;
    }
    // An empty request makes the geolocate service fall back to the IP address, over HTTPS
    QJsonObject request;
    request[QStringLiteral("considerIp")] = true;
    m_client.query(request);
}

void GeoIPProvider::handlePosition(const QGeoCoordinate& coordinate, double accuracy)
{
    m_coordinate = coordinate;
    m_coordinate.setAltitude(0.0);
    m_speed = 0.0;
    m_direction = 0.0;
    m_lastUpdate = QDateTime::currentDateTime();
    m_accuracy.setLevel(Accuracy::Level::Locality);
    m_accuracy.setHorizontal(accuracy);
    m_accuracy.setVertical(0.0);

    emit positionUpdated();
    qDebug() << "[GeoIP] Coordinate:" << m_coordinate << "Accuracy:" << m_accuracy.horizontal() << "m";
}
