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

#ifndef LOCATIONSETTINGSSERVICE_H
#define LOCATIONSETTINGSSERVICE_H

#include <QObject>

/*
 * D-Bus settings service exposed by the locationd base daemon
 * (org.nemomobile.location) at /org/nemomobile/location/settings.
 *
 * Applications must not modify the location state directly; all
 * changes are expected to go through this interface. Values are
 * persisted to the location state file, which the master observes
 * and applies to the providers live.
 */
class LocationSettingsService : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.nemomobile.location.Settings")
public:
    explicit LocationSettingsService(QObject* parent = nullptr);

public slots:
    bool GetLocationEnabled();
    void SetLocationEnabled(bool enabled);

    bool GetGpsEnabled();
    void SetGpsEnabled(bool enabled);

    bool GetMlsEnabled();
    void SetMlsEnabled(bool enabled);

    bool GetAgreementAccepted();
    void SetAgreementAccepted(bool accepted);

signals:
    void LocationEnabledChanged(bool enabled);
    void GpsEnabledChanged(bool enabled);
    void MlsEnabledChanged(bool enabled);
    void AgreementAcceptedChanged(bool accepted);

private:
    bool boolValue(const QString& key, bool defaultValue) const;
    void setBoolValue(const QString& key, bool value);

    QString m_path;
};

#endif // LOCATIONSETTINGSSERVICE_H
