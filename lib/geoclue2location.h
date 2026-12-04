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
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#ifndef GEOCLUE2LOCATION_H
#define GEOCLUE2LOCATION_H

#include <QObject>
#include <QDateTime>

#include "geocluetypes.h"

class GeoClue2Location : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.GeoClue2.Location")
    Q_PROPERTY(double Latitude READ latitude CONSTANT)
    Q_PROPERTY(double Longitude READ longitude CONSTANT)
    Q_PROPERTY(double Accuracy READ accuracy CONSTANT)
    Q_PROPERTY(double Altitude READ altitude CONSTANT)
    Q_PROPERTY(double Speed READ speed CONSTANT)
    Q_PROPERTY(double Heading READ heading CONSTANT)

public:
    explicit GeoClue2Location(double lat, double lon, double acc, double alt, double speed, double heading, const QDateTime& ts, QObject* parent = nullptr);

    double latitude() const { return m_lat; }
    double longitude() const { return m_lon; }
    double accuracy() const { return m_acc; }
    double altitude() const { return m_alt; }
    double speed() const { return m_speed; }
    double heading() const { return m_heading; }

private:
    double m_lat = 0.0;
    double m_lon = 0.0;
    double m_acc = 0.0;
    double m_alt = 0.0;
    double m_speed = 0.0;
    double m_heading = 0.0;
    QDateTime m_timestamp;
};

#endif // GEOCLUE2LOCATION_H