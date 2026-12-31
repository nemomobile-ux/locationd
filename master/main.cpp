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

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusError>
#include <QDebug>

#include "locationdaemonclientresolver.h"
#include "masteradaptor.h"

#ifdef ENABLE_GEOCLUE2
#include "geoclue2manager.h"
#endif

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    app.setApplicationName("geoclue-master");
    app.setOrganizationName("nemomobile");

    /* System service: serve the Geoclue API on the system bus */
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        qCritical() << "Cannot connect to system D-Bus:" << bus.lastError().message();
        return 1;
    }

    if (!bus.registerService("org.freedesktop.Geoclue.Master")) {
        qCritical() << "Cannot register D-Bus service:" << bus.lastError().message();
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
