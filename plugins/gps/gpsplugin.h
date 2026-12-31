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

#ifndef GPSPLUGIN_H
#define GPSPLUGIN_H

#include "iagpsassistance.h"
#include "ilocationprovider.h"
#include "nmeaparser.h"
#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVector>

class GPSProvider : public ILocationProvider, public IAgpsAssistance {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.nemomobile.locationd.ILocationProvider")
    Q_INTERFACES(ILocationProvider IAgpsAssistance)

public:
    explicit GPSProvider(QObject* parent = nullptr);
    ~GPSProvider() override;

    void setActive(bool active) override;
    /* Provider is available when the device is open. Requiring a position
     * fix here made the master skip the GPS provider (and its satellite
     * data) exactly while there is no fix yet. */
    bool isAvailable() const override { return m_fd >= 0; }
    int priority() const override { return 100; }

    QGeoCoordinate coordinate() const override { return m_coordinate; }

    double speed() const override { return m_speed; }
    double direction() const override { return m_direction; }

    Accuracy accuracy() const override { return m_accuracy; }
    SatellitesInfo satellites() const override { return m_satellites; }
    QDateTime lastUpdate() const override { return m_lastUpdate; }

    bool injectAssistanceData(const QByteArray& data) override;
    bool injectAssistanceData(const QByteArray& data, const QString& payloadType) override;
    bool handlesSuplInternally() const override { return m_handlesSuplInternally; }

public slots:
    void requestLocationUpdate() override;

private:
    void readData();
    void loadConfig();
    void openDevice();
    void sendCommand(const QString& cmd);

private:
    int m_fd = -1;
    QByteArray m_buffer;
    QString m_devicePath = QStringLiteral("/dev/ttyACM0");
    QString m_wakeupCommand;
    QString m_sleepCommand;
    bool m_active = false;
    bool m_handlesSuplInternally = false;
    bool m_allowAssistanceInjection = true;

    QGeoCoordinate m_coordinate;
    double m_speed = 0.0;
    double m_direction = 0.0;
    Accuracy m_accuracy;
    SatellitesInfo m_satellites;
    QDateTime m_lastUpdate;

    NMEAParser m_parser;
};

#endif // GPSPLUGIN_H
