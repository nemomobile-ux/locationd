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
 */

#include "locationsettingsservice.h"
#include "locationdaemonclientresolver.h"
#include "masteradaptor.h"

#ifdef ENABLE_GEOCLUE2
#include "geoclue2manager.h"
#endif

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusError>
#include <QDebug>

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    app.setApplicationName("locationd");
    app.setOrganizationName("nemomobile");

    /* locationd runs as a root system service on the system bus. It
     * owns org.nemomobile.location (base service + location settings)
     * and serves the GeoClue 1 compatible API as
     * org.freedesktop.Geoclue.Master from the same process. */
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        qCritical() << "Cannot connect to system D-Bus:" << bus.lastError().message();
        return 1;
    }

    if (!bus.registerService("org.nemomobile.location")) {
        qCritical() << "Cannot register D-Bus service:" << bus.lastError().message();
        return 1;
    }

    /* Applications change location settings through this interface;
     * the persisted state is applied to the providers live. */
    LocationSettingsService settingsService;
    if (!bus.registerObject(QStringLiteral("/org/nemomobile/location/settings"),
                            &settingsService,
                            QDBusConnection::ExportAllSlots
                                | QDBusConnection::ExportAllSignals)) {
        qCritical() << "Failed to register settings object:"
                    << bus.lastError().message();
        return 1;
    }

    if (!bus.registerService("org.freedesktop.Geoclue.Master")) {
        qCritical() << "Cannot register GeoClue Master D-Bus service:"
                    << bus.lastError().message();
        return 1;
    }

    // Shared plugin manager for all clients (avoids duplicate provider/API requests)
    PluginManager* pluginManager = new PluginManager();
    QString pluginPath = qEnvironmentVariable("LOCATIOND_PLUGIN_PATH", "/usr/lib/locationd/plugins/");
    pluginManager->loadPlugins(pluginPath);

    // Master service
    LocationDaemonClientResolver* clientService = new LocationDaemonClientResolver(pluginManager);
    MasterAdaptor masterAdaptor(clientService);

    if (!bus.registerObject(
            QStringLiteral("/org/freedesktop/Geoclue/Master"),
            clientService,
            QDBusConnection::ExportAdaptors)) {
        qCritical() << "Failed to register Master object:" << bus.lastError().message();
        return 1;
    }

    qInfo() << "GeoClue Master service started";

#ifdef ENABLE_GEOCLUE2
    if (!bus.registerService("org.freedesktop.GeoClue2")) {
        qWarning() << "Cannot register GeoClue2 D-Bus service:" << bus.lastError().message();
    } else {
        GeoClue2Manager* geoClue2Manager = new GeoClue2Manager(pluginManager);
        if (!bus.registerObject(QStringLiteral("/org/freedesktop/GeoClue2/Manager"),
                geoClue2Manager,
                QDBusConnection::ExportAllContents)) {
            qWarning() << "Failed to register GeoClue2 Manager object:" << bus.lastError().message();
        } else {
            qInfo() << "GeoClue2 Manager service started";
        }
    }
#endif

    return app.exec();
}
