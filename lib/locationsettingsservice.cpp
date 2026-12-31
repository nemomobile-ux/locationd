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

#include <QDir>
#include <QFileInfo>
#include <QSettings>

LocationSettingsService::LocationSettingsService(QObject* parent)
    : QObject(parent)
    , m_path(qEnvironmentVariable("LOCATIOND_SETTINGS_FILE",
                                  QStringLiteral("/var/lib/location/location.conf")))
{
}

bool LocationSettingsService::GetLocationEnabled()
{
    return boolValue(QStringLiteral("location/enabled"), true);
}

void LocationSettingsService::SetLocationEnabled(bool enabled)
{
    if (enabled == GetLocationEnabled())
        return;
    setBoolValue(QStringLiteral("location/enabled"), enabled);
    emit LocationEnabledChanged(enabled);
}

bool LocationSettingsService::GetGpsEnabled()
{
    return boolValue(QStringLiteral("location/gps/enabled"), true);
}

void LocationSettingsService::SetGpsEnabled(bool enabled)
{
    if (enabled == GetGpsEnabled())
        return;
    setBoolValue(QStringLiteral("location/gps/enabled"), enabled);
    emit GpsEnabledChanged(enabled);
}

bool LocationSettingsService::GetMlsEnabled()
{
    return boolValue(QStringLiteral("location/mls/enabled"), true);
}

void LocationSettingsService::SetMlsEnabled(bool enabled)
{
    if (enabled == GetMlsEnabled())
        return;
    setBoolValue(QStringLiteral("location/mls/enabled"), enabled);
    emit MlsEnabledChanged(enabled);
}

bool LocationSettingsService::GetAgreementAccepted()
{
    return boolValue(QStringLiteral("location/agreement_accepted"), false);
}

void LocationSettingsService::SetAgreementAccepted(bool accepted)
{
    if (accepted == GetAgreementAccepted())
        return;
    setBoolValue(QStringLiteral("location/agreement_accepted"), accepted);
    emit AgreementAcceptedChanged(accepted);
}

bool LocationSettingsService::boolValue(const QString& key, bool defaultValue) const
{
    QSettings settings(m_path, QSettings::IniFormat);
    return settings.value(key, defaultValue).toBool();
}

void LocationSettingsService::setBoolValue(const QString& key, bool value)
{
    QFileInfo info(m_path);
    QDir().mkpath(info.absolutePath());

    QSettings settings(m_path, QSettings::IniFormat);
    settings.setValue(key, value);
    settings.sync();
}
