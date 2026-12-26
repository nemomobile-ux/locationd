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

#include "wifiplugin.h"

#include <QDBusInterface>
#include <QDBusReply>
#include <QDebug>
#include <QJsonArray>
#include <QtDBus/QtDBus>

WifiProvider::WifiProvider(QObject* parent)
    : ILocationProvider(parent)
{
    m_timer.setInterval(60000);
    connect(&m_timer, &QTimer::timeout, this, &WifiProvider::requestLocationUpdate);
    connect(&m_client, &GeolocateClient::positionReceived, this, &WifiProvider::handlePosition);
    connect(&m_client, &GeolocateClient::failed, this, [](const QString& errorString) {
        qWarning() << "[WifiProvider] geolocate request failed:" << errorString;
    });
}

WifiProvider::~WifiProvider()
{
}

void WifiProvider::setActive(bool active)
{
    if (active == m_timer.isActive()) {
        return;
    }
    if (active) {
        m_timer.start();
        requestLocationUpdate();
    } else {
        m_timer.stop();
        m_available = false;
    }
}

void WifiProvider::requestLocationUpdate()
{
    fetchWifiData();
    if (m_accessPoints.isEmpty()) {
        return;
    }
    m_client.query(request(m_accessPoints));
}

bool WifiProvider::accessPointFromService(const QVariantMap& properties, WifiAccessPoint& accessPoint)
{
    const QString bssid = properties.value(QStringLiteral("BSSID")).toString();
    if (properties.value(QStringLiteral("Type")).toString() != QStringLiteral("wifi") || bssid.isEmpty()) {
        return false;
    }
    // Owners opt out of location services with this suffix
    if (properties.value(QStringLiteral("Name")).toString().endsWith(QStringLiteral("_nomap"))) {
        return false;
    }

    accessPoint.macAddress = bssid.toLower();
    // connman reports 120 + RSSI in dBm, capped at 100
    accessPoint.signalStrength = properties.value(QStringLiteral("Strength")).toInt() - 120;
    accessPoint.frequency = properties.value(QStringLiteral("Frequency")).toInt();
    return true;
}

QJsonObject WifiProvider::request(const QVector<WifiAccessPoint>& accessPoints)
{
    QJsonArray wifis;
    for (const WifiAccessPoint& accessPoint : accessPoints) {
        QJsonObject wifi;
        wifi[QStringLiteral("macAddress")] = accessPoint.macAddress;
        wifi[QStringLiteral("signalStrength")] = accessPoint.signalStrength;
        if (accessPoint.frequency > 0) {
            wifi[QStringLiteral("frequency")] = accessPoint.frequency;
        }
        wifis.append(wifi);
    }
    QJsonObject root;
    root[QStringLiteral("considerIp")] = false;
    root[QStringLiteral("wifiAccessPoints")] = wifis;
    return root;
}

void WifiProvider::fetchWifiData()
{
    m_accessPoints.clear();

    QDBusInterface manager("net.connman", "/", "net.connman.Manager", QDBusConnection::systemBus());
    if (!manager.isValid()) {
        qWarning() << "ConnMan Manager not available";
        return;
    }

    // GetServices gives the path and the properties of each service
    QDBusMessage reply = manager.call("GetServices");
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
        qWarning() << "Failed to get services from ConnMan";
        return;
    }

    const QDBusArgument services = reply.arguments().constFirst().value<QDBusArgument>();
    services.beginArray();
    while (!services.atEnd()) {
        QDBusObjectPath path;
        QVariantMap properties;
        services.beginStructure();
        services >> path >> properties;
        services.endStructure();

        WifiAccessPoint accessPoint;
        if (accessPointFromService(properties, accessPoint)) {
            m_accessPoints.append(accessPoint);
        }
    }
    services.endArray();

    qInfo() << "[WifiProvider] Found" << m_accessPoints.size() << "Wi-Fi access points";
}

void WifiProvider::handlePosition(const QGeoCoordinate& coordinate, double accuracy)
{
    m_available = true;
    m_accuracy.setLevel(Accuracy::Level::Street);
    m_accuracy.setHorizontal(accuracy);
    if (coordinate != m_coordinate) {
        m_coordinate = coordinate;
        m_lastUpdate = QDateTime::currentDateTime();
        emit positionUpdated();
    }
}
