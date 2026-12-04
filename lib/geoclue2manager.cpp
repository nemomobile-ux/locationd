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

#include "geoclue2manager.h"

#include "geoclue2client.h"
#include "pluginmanager.h"

#include <QDBusConnection>
#include <QDebug>

GeoClue2Manager::GeoClue2Manager(PluginManager* pluginManager, QObject* parent)
    : QObject(parent)
    , m_pluginManager(pluginManager)
{
}

QDBusObjectPath GeoClue2Manager::GetClient()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    QString path = QString("/org/freedesktop/GeoClue2/Client/%1").arg(++m_clientCount);
    GeoClue2Client* client = new GeoClue2Client(m_pluginManager, this, path, this);
    if (!bus.registerObject(path, client, QDBusConnection::ExportAllContents)) {
        qWarning() << "Failed to register GeoClue2 client:" << path << bus.lastError().message();
    }
    return QDBusObjectPath(path);
}

void GeoClue2Manager::updateInUse()
{
    bool inUse = m_activeClients > 0;
    if (inUse != m_inUse) {
        m_inUse = inUse;
        emit InUseChanged();
    }
}