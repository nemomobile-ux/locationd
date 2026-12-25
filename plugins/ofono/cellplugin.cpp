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

#include "cellplugin.h"

#include <QDBusInterface>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

CellProvider::CellProvider(QObject* parent)
    : ILocationProvider(parent)
{
    m_timer.setInterval(60000);
    connect(&m_timer, &QTimer::timeout, this, &CellProvider::requestLocationUpdate);
    connect(&m_client, &GeolocateClient::positionReceived, this, &CellProvider::handlePosition);
    connect(&m_client, &GeolocateClient::failed, this, [](const QString& errorString) {
        qWarning() << "CellProvider: geolocate request failed:" << errorString;
    });
}

CellProvider::~CellProvider()
{
}

void CellProvider::setActive(bool active)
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

void CellProvider::requestLocationUpdate()
{
    fetchCellData();

    if (m_cells.isEmpty()) {
        qWarning() << "CellProvider: no cell data";
        m_available = false;
        return;
    }

    m_client.query(request(m_cells));
}

bool CellProvider::cellFromRegistration(const QVariantMap& properties, CellTower& cell)
{
    if (!properties.contains("CellId")) {
        return false;
    }

    cell.cellId = properties["CellId"].toInt();
    cell.locationAreaCode = properties["LocationAreaCode"].toInt();
    cell.mobileCountryCode = properties["MobileCountryCode"].toString().toInt();
    cell.mobileNetworkCode = properties["MobileNetworkCode"].toString().toInt();

    // oFono technology names to the radio types of the geolocate API
    const QString technology = properties.value("Technology").toString();
    if (technology == "gsm" || technology == "gprs" || technology == "edge") {
        cell.radioType = "gsm";
    } else if (technology == "umts" || technology.startsWith("hs")) {
        cell.radioType = "wcdma";
    } else if (technology == "lte") {
        cell.radioType = "lte";
    } else {
        cell.radioType.clear();
    }
    return true;
}

QJsonObject CellProvider::request(const QVector<CellTower>& cells)
{
    QJsonArray towers;
    for (const CellTower& t : cells) {
        QJsonObject c;
        c["cellId"] = t.cellId;
        c["locationAreaCode"] = t.locationAreaCode;
        c["mobileCountryCode"] = t.mobileCountryCode;
        c["mobileNetworkCode"] = t.mobileNetworkCode;
        if (!t.radioType.isEmpty()) {
            c["radioType"] = t.radioType;
        }
        towers.append(c);
    }

    QJsonObject root;
    root["considerIp"] = false;
    root["cellTowers"] = towers;
    return root;
}

void CellProvider::fetchCellData()
{
    m_cells.clear();

    QDBusInterface manager(
        "org.ofono",
        "/",
        "org.ofono.Manager",
        QDBusConnection::systemBus());

    // GetModems gives the path and the properties of each modem
    QDBusMessage modems = manager.call("GetModems");
    if (modems.type() != QDBusMessage::ReplyMessage || modems.arguments().isEmpty())
        return;

    QList<QDBusObjectPath> paths;
    const QDBusArgument modemList = modems.arguments().constFirst().value<QDBusArgument>();
    modemList.beginArray();
    while (!modemList.atEnd()) {
        QDBusObjectPath path;
        QVariantMap properties;
        modemList.beginStructure();
        modemList >> path >> properties;
        modemList.endStructure();
        paths.append(path);
    }
    modemList.endArray();

    for (const QDBusObjectPath& path : paths) {
        QDBusInterface netreg(
            "org.ofono",
            path.path(),
            "org.ofono.NetworkRegistration",
            QDBusConnection::systemBus());

        if (!netreg.isValid())
            continue;

        QDBusReply<QVariantMap> props = netreg.call("GetProperties");

        if (!props.isValid())
            continue;

        CellTower c;
        if (cellFromRegistration(props.value(), c)) {
            m_cells.append(c);
        }
    }

    qInfo() << "CellProvider:" << m_cells.size() << "cells collected";
}

void CellProvider::handlePosition(const QGeoCoordinate& coordinate, double accuracy)
{
    if (coordinate != m_coordinate) {
        m_coordinate = coordinate;
        m_lastUpdate = QDateTime::currentDateTime();
        emit positionUpdated();
    }

    m_accuracy.setLevel(Accuracy::Level::Street);
    m_accuracy.setHorizontal(accuracy);

    m_available = true;

    qInfo() << "[CellProvider] Location updated:" << coordinate << "accuracy:" << accuracy;
}

bool CellProvider::hasCellInfo() const
{
    return !m_cells.isEmpty() && m_cells.first().mobileCountryCode > 0;
}

SuplCodec::CellInfo CellProvider::cellInfo() const
{
    SuplCodec::CellInfo info;
    if (m_cells.isEmpty())
        return info;

    const CellTower& c = m_cells.first();
    info.type = SuplCodec::CellInfo::Lte;
    info.mcc = static_cast<quint16>(qMax(0, c.mobileCountryCode));
    info.mnc = static_cast<quint16>(qMax(0, c.mobileNetworkCode));
    info.cellId = static_cast<quint32>(qMax(0, c.cellId));
    info.trackingAreaCode = static_cast<quint16>(qMax(0, c.locationAreaCode));
    info.physCellId = 0;
    info.hasMcc = c.mobileCountryCode > 0;
    return info;
}
