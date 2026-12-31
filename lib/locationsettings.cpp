/*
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

#include "locationsettings.h"
#include <QDebug>
#include <QFileInfo>
#include <QSettings>

LocationSettings::LocationSettings(const QString& path, QObject* parent)
    : QObject(parent)
    , m_path(path)
{
    // The settings UI replaces the file, so watch the directory too
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &LocationSettings::reload);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &LocationSettings::reload);
    m_watcher.addPath(QFileInfo(m_path).absolutePath());
    reload();
}

bool LocationSettings::providerEnabled(const QString& name) const
{
    if (!m_locationEnabled)
        return false;

    if (m_disabledProviders.contains(name))
        return false;

    /* The settings UI exposes a single "satellites" toggle (gps/enabled)
     * and a single "online services" toggle (mls/enabled). Map them to
     * the actual provider names so the toggles affect all relevant
     * providers, not only a provider literally named "gps" or "mls". */
    const bool gpsDisabled = m_disabledProviders.contains(QStringLiteral("gps"));
    const bool mlsDisabled = m_disabledProviders.contains(QStringLiteral("mls"));

    if (gpsDisabled && (name == QLatin1String("gps") || name == QLatin1String("ubx")))
        return false;
    if (mlsDisabled && (name == QLatin1String("wifi") || name == QLatin1String("geoip") || name == QLatin1String("cell")))
        return false;

    return true;
}

QVariant LocationSettings::value(const QString& key, const QVariant& defaultValue) const
{
    return m_values.value(key, defaultValue);
}

void LocationSettings::reload()
{
    bool locationEnabled = true;
    QStringList disabledProviders;
    QVariantMap values;

    if (QFileInfo::exists(m_path)) {
        if (!m_watcher.files().contains(m_path)) {
            m_watcher.addPath(m_path);
        }

        QSettings settings(m_path, QSettings::IniFormat);
        settings.beginGroup(QStringLiteral("location"));
        locationEnabled = settings.value(QStringLiteral("enabled"), true).toBool();
        const QStringList groups = settings.childGroups();
        for (const QString& group : groups) {
            if (!settings.value(group + QStringLiteral("/enabled"), true).toBool()) {
                disabledProviders.append(group);
            }
        }
        const QStringList keys = settings.allKeys();
        for (const QString& key : keys) {
            values.insert(key, settings.value(key));
        }
    }

    if (locationEnabled == m_locationEnabled && disabledProviders == m_disabledProviders && values == m_values) {
        return;
    }

    m_locationEnabled = locationEnabled;
    m_disabledProviders = disabledProviders;
    m_values = values;
    qInfo() << "Location settings:" << (m_locationEnabled ? "enabled" : "disabled")
            << "disabled providers:" << m_disabledProviders;
    emit changed();
}
