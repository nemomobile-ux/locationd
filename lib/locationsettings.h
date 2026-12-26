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

#ifndef LOCATIONSETTINGS_H
#define LOCATIONSETTINGS_H

#include <QFileSystemWatcher>
#include <QObject>
#include <QString>
#include <QVariantMap>

// Reads the location settings that the system settings UI writes
// (nemo-qml-plugin-systemsettings LocationSettings), for example:
//
//   [location]
//   enabled=true
//   gps\enabled=false
//
// "enabled" switches location off for all providers, "NAME\enabled" switches off the provider
// loaded from the plugin libNAME.so. A missing file or key means enabled. value() gives any
// other key of the group, for example "agps/host".
class LocationSettings : public QObject {
    Q_OBJECT
public:
    explicit LocationSettings(const QString& path, QObject* parent = nullptr);

    bool locationEnabled() const { return m_locationEnabled; }
    bool providerEnabled(const QString& name) const;
    QVariant value(const QString& key, const QVariant& defaultValue) const;

signals:
    void changed();

private slots:
    void reload();

private:
    QString m_path;
    QFileSystemWatcher m_watcher;
    bool m_locationEnabled = true;
    QStringList m_disabledProviders;
    QVariantMap m_values;
};

#endif // LOCATIONSETTINGS_H
