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

#ifndef FAKEPROVIDER_H
#define FAKEPROVIDER_H

#include "ilocationprovider.h"

// Test provider with a fixed position, available while it is active
class FakeProvider : public ILocationProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.nemomobile.locationd.ILocationProvider")
    Q_INTERFACES(ILocationProvider)
    Q_PROPERTY(bool active READ isActive)
public:
    explicit FakeProvider(QObject* parent = nullptr)
        : ILocationProvider(parent)
    {
    }

    void setActive(bool active) override { m_active = active; }
    bool isActive() const { return m_active; }

    bool isAvailable() const override { return m_active; }
    int priority() const override { return 100; }
    QGeoCoordinate coordinate() const override { return QGeoCoordinate(49.19, 16.61); }
    double speed() const override { return 0.0; }
    double direction() const override { return 0.0; }
    Accuracy accuracy() const override { return Accuracy(); }
    QDateTime lastUpdate() const override { return QDateTime::currentDateTimeUtc(); }
    SatellitesInfo satellites() const override { return SatellitesInfo(); }

private:
    bool m_active = false;
};

#endif // FAKEPROVIDER_H
