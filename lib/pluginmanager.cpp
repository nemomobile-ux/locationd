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

#include "pluginmanager.h"
#include "iagpscellinfo.h"
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QPluginLoader>

#ifdef ENABLE_MCE_DSME
#include "powermanager.h"
#endif

PluginManager::PluginManager(QObject* parent)
    : QObject(parent)
    , m_agpsManager(new AgpsManager(this))
    , m_settings(new LocationSettings(
          qEnvironmentVariable("LOCATIOND_SETTINGS_FILE", "/var/lib/location/location.conf"), this))
{
    m_agpsManager->loadConfig(m_settings);
    connect(m_settings, &LocationSettings::changed, this, &PluginManager::applySettings);

    connect(QDBusConnection::systemBus().interface(), &QDBusConnectionInterface::serviceOwnerChanged,
        this, &PluginManager::onNameOwnerChanged);

#ifdef ENABLE_MCE_DSME
    new PowerManager(this, this);
#endif
}

void PluginManager::loadPlugins(const QString& path)
{
    QDir dir(path);
    if (!dir.exists()) {
        qWarning() << "Plugin directory does not exist:" << path;
        return;
    }

    const QStringList files = dir.entryList(QDir::Files);
    for (const QString& file : files) {
        const QString fullPath = dir.absoluteFilePath(file);
        QPluginLoader loader(fullPath);
        QObject* pluginObj = loader.instance();
        if (!pluginObj) {
            qWarning() << "Failed to load plugin:" << fullPath << loader.errorString();
            continue;
        }

        auto provider = qobject_cast<ILocationProvider*>(pluginObj);
        if (provider) {
            qInfo() << "Loaded provider:" << provider->metaObject()->className();
            connect(provider, &ILocationProvider::positionUpdated, this, &PluginManager::getProviderPosition);
            connect(provider, &ILocationProvider::satellitesUpdated, this, &PluginManager::providerSatellitesUpdated);
            m_providers.append(provider);
            // Settings name of the provider: libgps.so is "gps"
            QString name = QFileInfo(fullPath).baseName();
            if (name.startsWith(QStringLiteral("lib"))) {
                name.remove(0, 3);
            }
            m_providerNames.insert(provider, name);
            m_agpsManager->registerSink(pluginObj);
            m_agpsManager->registerCellInfoSource(pluginObj);
            continue;
        }

        auto rev = qobject_cast<IReverseGeocodeProvider*>(pluginObj);
        if (rev) {
            if (!m_reverseGeocodeProvider) {
                qInfo() << "Loaded reverse geocode provider:" << rev->metaObject()->className();
                m_reverseGeocodeProvider = rev;
                m_agpsManager->registerSink(pluginObj);
            } else {
                qWarning() << "Reverse geocode provider already loaded, ignoring:" << fullPath;
                loader.unload();
            }
            continue;
        }

        if (qobject_cast<IAgpsAssistance*>(pluginObj)) {
            qInfo() << "Loaded AGPS assistance sink:" << pluginObj->metaObject()->className();
            m_agpsManager->registerSink(pluginObj);
            continue;
        }

        qWarning() << "Plugin is not a supported provider type:" << fullPath;
        loader.unload();
    }
}

void PluginManager::setActive(bool active)
{
    if (!m_powerAllowed && active) {
        m_active = false;
        return;
    }
    m_active = active;
    if (active) {
        foreach (ILocationProvider* p, m_providers) {
            p->setActive(providerEnabled(p));
        }
        if (m_settings->locationEnabled()) {
            m_agpsManager->requestAssistance();
        }
        getProviderPosition();
    } else {
        foreach (ILocationProvider* p, m_providers) {
            p->setActive(false);
        }
    }
}

void PluginManager::setPowerAllowed(bool allowed)
{
    m_powerAllowed = allowed;
    if (!allowed) {
        setActive(false);
    } else {
        // reactivate if there are clients
        if (!m_clients.isEmpty()) {
            setActive(true);
        }
    }
}

void PluginManager::getProviderPosition()
{
    ILocationProvider* best = nullptr;

    for (ILocationProvider* p : m_providers) {
        if (!providerEnabled(p)) {
            continue;
        }
        if (!p->isAvailable()) {
            qDebug() << p->metaObject()->className() << "is not available";
            continue;
        }
        if (!best) {
            best = p;
        } else if (p->priority() > best->priority()
            || (p->priority() == best->priority()
                && p->accuracy().horizontal() < best->accuracy().horizontal())) {
            best = p;
        }
    }

    if (!best) {
        qWarning() << "WITHOUT PROVIDERS!";
        return;
    }

    bool bestChanged = (best != m_bestProvider);
    if (bestChanged) {
        m_bestProvider = best;
        emit bestProviderChanged();
    }

    /* The best provider serves satellite data, but a provider without a
     * position fix (e.g. GPS waiting for satellites) must not mask
     * position updates from other available providers. */
    ILocationProvider* positionProvider = nullptr;
    if (m_bestProvider && m_bestProvider->coordinate().isValid()) {
        positionProvider = m_bestProvider;
    } else {
        for (ILocationProvider* p : m_providers) {
            if (!providerEnabled(p) || !p->isAvailable())
                continue;
            if (!p->coordinate().isValid())
                continue;
            if (!positionProvider || p->priority() > positionProvider->priority())
                positionProvider = p;
        }
    }

    if (positionProvider) {
        bool coordChanged = (positionProvider->coordinate() != m_lastCoord);
        m_lastCoord = positionProvider->coordinate();
        m_lastUpdate = positionProvider->lastUpdate();
        m_lastAccuracy = positionProvider->accuracy();
        if (coordChanged || bestChanged) {
            emit providerPositionUpdated();
        }
    }
}

bool PluginManager::providerEnabled(ILocationProvider* provider) const
{
    return m_settings->providerEnabled(m_providerNames.value(provider));
}

void PluginManager::applySettings()
{
    m_agpsManager->loadConfig(m_settings);

    // Forget the position of a provider that was switched off
    m_bestProvider = nullptr;
    m_lastCoord = QGeoCoordinate();

    if (m_active) {
        setActive(true);
    }
    emit bestProviderChanged();
}

void PluginManager::onNameOwnerChanged(const QString& name, const QString& oldOwner, const QString& newOwner)
{
    Q_UNUSED(oldOwner);
    if (newOwner.isEmpty()) {
        return;
    }

    uint pid = QDBusConnection::systemBus().interface()->servicePid(newOwner);
    QString link = QString("/proc/%1/exe").arg(pid);
    qDebug() << "Connecting:" << QFileInfo(link).symLinkTarget();

    if (name.startsWith(":")) {
        if (!newOwner.isEmpty()) {
            m_clients.insert(name);
            activateProviders();
        } else {
            m_clients.remove(name);
            if (m_clients.isEmpty())
                deactivateProviders();
        }
    }
}

void PluginManager::activateProviders()
{
    if (m_active)
        return;

    qInfo() << "Activating providers";
    m_active = true;
}

void PluginManager::deactivateProviders()
{
    if (!m_active)
        return;

    qInfo() << "Deactivating providers";
    m_active = false;

    foreach (ILocationProvider* p, m_providers) {
        p->setActive(false);
    }
    m_bestProvider = nullptr;
}
