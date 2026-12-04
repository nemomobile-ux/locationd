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

#ifndef GEOCLUE2MANAGER_H
#define GEOCLUE2MANAGER_H

#include <QDBusContext>
#include <QDBusObjectPath>
#include <QObject>

class PluginManager;

class GeoClue2Manager : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.GeoClue2.Manager")
    Q_PROPERTY(bool InUse READ inUse NOTIFY InUseChanged)
    Q_PROPERTY(uint AvailableAccuracyLevel READ availableAccuracyLevel CONSTANT)

public:
    explicit GeoClue2Manager(PluginManager* pluginManager, QObject* parent = nullptr);

    bool inUse() const { return m_inUse; }
    uint availableAccuracyLevel() const { return 8; } // Exact

public slots:
    QDBusObjectPath GetClient();

signals:
    void InUseChanged();

private:
    void updateInUse();

    PluginManager* m_pluginManager;
    int m_clientCount = 0;
    int m_activeClients = 0;
    bool m_inUse = false;

    friend class GeoClue2Client;
};

#endif // GEOCLUE2MANAGER_H