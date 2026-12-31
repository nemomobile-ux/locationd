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

#ifndef PLUGINMANAGER_H
#define PLUGINMANAGER_H

#include "agpsmanager.h"
#include "ilocationprovider.h"
#include "ireversegeocodeprovider.h"
#include "locationsettings.h"
#include <QHash>
#include <QList>
#include <QObject>

class PluginManager : public QObject {
    Q_OBJECT
public:
    explicit PluginManager(QObject* parent = nullptr);
    void loadPlugins(const QString& path);
    ILocationProvider* bestProvider() const { return m_bestProvider; }
    IReverseGeocodeProvider* reverseGeocodeProvider() const { return m_reverseGeocodeProvider; }
    AgpsManager* agpsManager() const { return m_agpsManager; }
    QGeoCoordinate lastCoordinate() const { return m_lastCoord; }
    QDateTime lastUpdate() const { return m_lastUpdate; }
    Accuracy lastAccuracy() const { return m_lastAccuracy; }
    bool hasPosition() const { return m_lastCoord.isValid(); }
    void setActive(bool active);
    void setPowerAllowed(bool allowed);

signals:
    void bestProviderChanged();
    void providerPositionUpdated();
    void providerSatellitesUpdated();

private slots:
    void onNameOwnerChanged(const QString& name, const QString& oldOwner, const QString& newOwner);
    void getProviderPosition();
    void applySettings();

private:
    QList<ILocationProvider*> m_providers;
    QHash<ILocationProvider*, QString> m_providerNames;
    LocationSettings* m_settings = nullptr;
    ILocationProvider* m_bestProvider = nullptr;
    IReverseGeocodeProvider* m_reverseGeocodeProvider = nullptr;
    AgpsManager* m_agpsManager = nullptr;

    QGeoCoordinate m_lastCoord;
    QDateTime m_lastUpdate;
    Accuracy m_lastAccuracy;

    QSet<QString> m_clients;
    bool m_active = false;
    bool m_powerAllowed = true;

    void activateProviders();
    void deactivateProviders();
    bool providerEnabled(ILocationProvider* provider) const;
};

#endif // PLUGINMANAGER_H
