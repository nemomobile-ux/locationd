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

#ifndef GEOCLUE2CLIENT_H
#define GEOCLUE2CLIENT_H

#include <QDBusContext>
#include <QDBusObjectPath>
#include <QObject>

class GeoClue2Manager;
class PluginManager;
class GeoClue2Location;

class GeoClue2Client : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.GeoClue2.Client")
    Q_PROPERTY(QDBusObjectPath Location READ location NOTIFY LocationChanged)
    Q_PROPERTY(uint DistanceThreshold READ distanceThreshold WRITE setDistanceThreshold NOTIFY DistanceThresholdChanged)
    Q_PROPERTY(QString DesktopId READ desktopId WRITE setDesktopId NOTIFY DesktopIdChanged)
    Q_PROPERTY(uint RequestedAccuracyLevel READ requestedAccuracyLevel WRITE setRequestedAccuracyLevel NOTIFY RequestedAccuracyLevelChanged)
    Q_PROPERTY(bool Active READ active NOTIFY ActiveChanged)

public:
    explicit GeoClue2Client(PluginManager* pluginManager, GeoClue2Manager* manager, const QString& path, QObject* parent = nullptr);

    QDBusObjectPath location() const;
    uint distanceThreshold() const { return m_distanceThreshold; }
    void setDistanceThreshold(uint threshold);
    QString desktopId() const { return m_desktopId; }
    void setDesktopId(const QString& id);
    uint requestedAccuracyLevel() const { return m_requestedAccuracyLevel; }
    void setRequestedAccuracyLevel(uint level);
    bool active() const { return m_active; }

public slots:
    void Start();
    void Stop();

signals:
    void LocationUpdated(const QDBusObjectPath& oldLocation, const QDBusObjectPath& newLocation);
    void LocationChanged();
    void DistanceThresholdChanged();
    void DesktopIdChanged();
    void RequestedAccuracyLevelChanged();
    void ActiveChanged();

private slots:
    void onPositionUpdated();

private:
    PluginManager* m_pluginManager;
    GeoClue2Manager* m_manager;
    QString m_path;
    GeoClue2Location* m_locationObject = nullptr;
    QDBusObjectPath m_locationPath = QDBusObjectPath("/");
    uint m_distanceThreshold = 0;
    QString m_desktopId;
    uint m_requestedAccuracyLevel = 0;
    bool m_active = false;
};

#endif // GEOCLUE2CLIENT_H