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
    return m_locationEnabled && !m_disabledProviders.contains(name);
}

void LocationSettings::reload()
{
    bool locationEnabled = true;
    QStringList disabledProviders;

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
    }

    if (locationEnabled == m_locationEnabled && disabledProviders == m_disabledProviders) {
        return;
    }

    m_locationEnabled = locationEnabled;
    m_disabledProviders = disabledProviders;
    qInfo() << "Location settings:" << (m_locationEnabled ? "enabled" : "disabled")
            << "disabled providers:" << m_disabledProviders;
    emit changed();
}
