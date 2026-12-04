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

#ifndef NOMINATIMPROVIDER_H
#define NOMINATIMPROVIDER_H

#include "ireversegeocodeprovider.h"

#include <QNetworkAccessManager>

class NominatimProvider : public IReverseGeocodeProvider {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.nemomobile.locationd.IReverseGeocodeProvider")
    Q_INTERFACES(IReverseGeocodeProvider)

public:
    explicit NominatimProvider(QObject* parent = nullptr);

    bool isAvailable() const override { return true; }
    QVariantMap reverseGeocode(double latitude, double longitude, Accuracy& addressAccuracy) override;

private:
    QNetworkAccessManager m_network;
};

#endif // NOMINATIMPROVIDER_H