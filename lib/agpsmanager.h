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

#ifndef AGPSMANAGER_H
#define AGPSMANAGER_H

#include <QDateTime>
#include <QObject>
#include <QPointer>

#include "iagpsassistance.h"
#include "iagpscellinfo.h"
#include "suplclient.h"

class LocationSettings;

class AgpsManager : public QObject {
    Q_OBJECT
public:
    explicit AgpsManager(QObject* parent = nullptr);

    // Keys "agps/enabled", "agps/host", "agps/port", "agps/tls" of the settings override agps.conf
    void loadConfig(const LocationSettings* settings = nullptr);
    void registerSink(QObject* object);
    void unregisterSink(QObject* object);
    void registerCellInfoSource(QObject* object);

    bool isEnabled() const { return m_enabled; }
    SuplClient* suplClient() const { return m_suplClient; }

public slots:
    void requestAssistance();

private slots:
    void onAssistanceDataReady(const QByteArray& data, const QString& payloadType);
    void onSuplError(const QString& errorString);

private:
    SuplClient* m_suplClient = nullptr;
    QList<QPointer<QObject>> m_sinks;
    QList<QPointer<QObject>> m_cellInfoSources;
    SuplCodec::Profile m_profile;
    bool m_enabled = false;
    qint64 m_minRequestIntervalMs = 30000;
    qint64 m_assistanceTtlMs = 0;
    QDateTime m_lastRequestAt;
    QDateTime m_lastAssistanceAt;
};

#endif // AGPSMANAGER_H
