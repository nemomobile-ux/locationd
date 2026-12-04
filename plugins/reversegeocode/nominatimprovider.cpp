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

#include "nominatimprovider.h"

#include <QDebug>
#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>

NominatimProvider::NominatimProvider(QObject* parent)
    : IReverseGeocodeProvider(parent)
{
}

QVariantMap NominatimProvider::reverseGeocode(double latitude, double longitude, Accuracy& addressAccuracy)
{
    QVariantMap result;
    addressAccuracy = Accuracy();

    QString baseUrl = qEnvironmentVariable("LOCATIOND_REVERSE_GEOCODE_URL",
                                           "https://nominatim.openstreetmap.org/reverse");
    QUrl url(baseUrl);
    QUrlQuery query;
    query.addQueryItem("format", "jsonv2");
    query.addQueryItem("lat", QString::number(latitude, 'f', 7));
    query.addQueryItem("lon", QString::number(longitude, 'f', 7));
    query.addQueryItem("addressdetails", "1");
    url.setQuery(query);

    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("locationd/1.0"));
    QNetworkReply* reply = m_network.get(request);

    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    if (reply->error() != QNetworkReply::NoError) {
        qWarning() << "Reverse geocode failed:" << reply->errorString();
        reply->deleteLater();
        return result;
    }

    QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
    reply->deleteLater();
    if (!doc.isObject()) {
        return result;
    }

    QJsonObject obj = doc.object();
    QJsonObject addr = obj.value("address").toObject();

    auto add = [&](const QString& key, const QJsonValue& val) {
        if (val.isString() && !val.toString().isEmpty()) {
            result[key] = val.toString();
        }
    };

    add("country", addr.value("country"));
    add("countrycode", addr.value("country_code"));
    add("region", addr.value("state"));
    add("county", addr.value("county"));
    add("locality", addr.value("city").isString() ? addr.value("city")
                  : addr.value("town").isString()  ? addr.value("town")
                                                   : addr.value("village"));
    add("postalcode", addr.value("postcode"));
    add("street", addr.value("road"));
    add("area", addr.value("suburb"));

    if (obj.contains("display_name")) {
        result["description"] = obj.value("display_name").toString();
    }

    addressAccuracy.setLevel(Accuracy::Street);
    addressAccuracy.setHorizontal(100.0);
    addressAccuracy.setVertical(0.0);

    return result;
}