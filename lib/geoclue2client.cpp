/*
 * Copyright (C) 2026 Chupligin Sergey <neochapay@gmail.com>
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

#include "geoclue2client.h"

#include "geoclue2location.h"
#include "geoclue2manager.h"
#include "pluginmanager.h"

#include <QDBusConnection>
#include <QDebug>

GeoClue2Client::GeoClue2Client(PluginManager* pluginManager, GeoClue2Manager* manager, const QString& path, QObject* parent)
    : QObject(parent)
    , m_pluginManager(pluginManager)
    , m_manager(manager)
    , m_path(path)
{
    connect(m_pluginManager, &PluginManager::providerPositionUpdated, this, &GeoClue2Client::onPositionUpdated);
}

QDBusObjectPath GeoClue2Client::location() const
{
    return m_locationPath;
}

void GeoClue2Client::setDistanceThreshold(uint threshold)
{
    if (m_distanceThreshold != threshold) {
        m_distanceThreshold = threshold;
        emit DistanceThresholdChanged();
    }
}

void GeoClue2Client::setDesktopId(const QString& id)
{
    if (m_desktopId != id) {
        m_desktopId = id;
        emit DesktopIdChanged();
    }
}

void GeoClue2Client::setRequestedAccuracyLevel(uint level)
{
    if (m_requestedAccuracyLevel != level) {
        m_requestedAccuracyLevel = level;
        emit RequestedAccuracyLevelChanged();
    }
}

void GeoClue2Client::Start()
{
    if (m_active)
        return;
    m_active = true;
    emit ActiveChanged();
    if (m_manager) {
        m_manager->m_activeClients++;
        m_manager->updateInUse();
    }
    if (m_pluginManager) {
        m_pluginManager->setActive(true);
    }
    onPositionUpdated();
}

void GeoClue2Client::Stop()
{
    if (!m_active)
        return;
    m_active = false;
    emit ActiveChanged();
    if (m_manager) {
        m_manager->m_activeClients--;
        m_manager->updateInUse();
    }
}

void GeoClue2Client::onPositionUpdated()
{
    if (!m_active || !m_pluginManager)
        return;

    QGeoCoordinate coord;
    double acc = 0.0;
    double alt = 0.0;
    double speed = 0.0;
    double heading = 0.0;
    QDateTime ts;

    if (m_pluginManager->bestProvider() && m_pluginManager->bestProvider()->coordinate().isValid()) {
        auto p = m_pluginManager->bestProvider();
        coord = p->coordinate();
        acc = p->accuracy().horizontal();
        alt = coord.altitude();
        speed = p->speed();
        heading = p->direction();
        ts = p->lastUpdate();
    } else if (m_pluginManager->hasPosition()) {
        coord = m_pluginManager->lastCoordinate();
        acc = m_pluginManager->lastAccuracy().horizontal();
        alt = coord.altitude();
        ts = m_pluginManager->lastUpdate();
    } else {
        return;
    }

    if (!coord.isValid())
        return;

    static int locCount = 0;
    QString locPath = m_path + QString("/Location/%1").arg(++locCount);
    GeoClue2Location* loc = new GeoClue2Location(coord.latitude(), coord.longitude(), acc, alt, speed, heading, ts, this);

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.registerObject(locPath, loc, QDBusConnection::ExportAllContents)) {
        qWarning() << "Failed to register GeoClue2 location:" << locPath;
        loc->deleteLater();
        return;
    }

    QDBusObjectPath oldPath = m_locationPath;
    m_locationPath = QDBusObjectPath(locPath);
    emit LocationChanged();
    emit LocationUpdated(oldPath, m_locationPath);
}