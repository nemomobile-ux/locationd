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

#include "agpsmanager.h"
#include "locationsettings.h"

#include <QDebug>
#include <QSettings>

AgpsManager::AgpsManager(QObject* parent)
    : QObject(parent)
    , m_suplClient(new SuplClient(this))
{
    connect(m_suplClient, &SuplClient::assistanceDataReady, this, &AgpsManager::onAssistanceDataReady);
    connect(m_suplClient, &SuplClient::errorOccurred, this, &AgpsManager::onSuplError);
    loadConfig();
}

void AgpsManager::loadConfig(const LocationSettings* locationSettings)
{
    const QString configPath = qEnvironmentVariable("LOCATIOND_AGPS_CONFIG", "/etc/locationd/agps.conf");
    QSettings settings(configPath, QSettings::IniFormat);

    m_enabled = settings.value("enabled", true).toBool();
    QString host = settings.value("suplHost", QString()).toString();
    quint16 port = static_cast<quint16>(settings.value("suplPort", 7275).toUInt());
    bool useTls = settings.value("useTls", true).toBool();
    if (locationSettings) {
        m_enabled = locationSettings->value("agps/enabled", m_enabled).toBool();
        host = locationSettings->value("agps/host", host).toString();
        port = static_cast<quint16>(locationSettings->value("agps/port", port).toUInt());
        useTls = locationSettings->value("agps/tls", useTls).toBool();
    }
    const QString caCertificatesPath = settings.value("caCertificatesPath", QString()).toString();

    m_suplClient->setServer(host, port, useTls);
    m_suplClient->setCaCertificatesPath(caCertificatesPath);
    m_suplClient->setTimeoutMs(settings.value("timeoutMs", 20000).toInt());
    m_suplClient->setMaxRetries(settings.value("maxRetries", 1).toInt());
    m_suplClient->setRetryDelayMs(settings.value("retryDelayMs", 2000).toInt());
    m_minRequestIntervalMs = qMax<qint64>(0, settings.value("minRequestIntervalMs", 30000).toLongLong());
    m_assistanceTtlMs = qMax<qint64>(0, settings.value("assistanceTtlMs", 0).toLongLong());

    const QString setIdType = settings.value("setIdType", QString()).toString().toLower();
    const QString setIdValue = settings.value("setId", QString()).toString();
    if (!setIdType.isEmpty() && !setIdValue.isEmpty()) {
        if (setIdType == QStringLiteral("ipv4")) {
            const QStringList parts = setIdValue.split('.');
            QByteArray ip;
            if (parts.size() == 4) {
                for (const QString& p : parts)
                    ip.append(static_cast<char>(p.toUInt() & 0xff));
            } else {
                ip = QByteArray::fromHex(setIdValue.toLatin1());
            }
            if (ip.size() == 4)
                m_suplClient->setSetId(ip, SuplCodec::SessionId::SetIpV4);
        } else if (setIdType == QStringLiteral("ipv6")) {
            const QByteArray ip = QByteArray::fromHex(setIdValue.toLatin1());
            if (ip.size() == 16)
                m_suplClient->setSetId(ip, SuplCodec::SessionId::SetIpV6);
        } else if (setIdType == QStringLiteral("imsi")) {
            QByteArray imsi = QByteArray::fromHex(setIdValue.toLatin1());
            if (imsi.isEmpty())
                imsi = setIdValue.toLatin1();
            m_suplClient->setSetId(imsi, SuplCodec::SessionId::Imsi);
        }
    }

    SuplCodec::Profile profile;
    const QString cellType = settings.value("cellType", QStringLiteral("lte")).toString().toLower();
    if (cellType == QStringLiteral("lte")) {
        profile.cellInfo.type = SuplCodec::CellInfo::Lte;
        profile.cellInfo.hasMcc = settings.contains("mcc");
        profile.cellInfo.mcc = static_cast<quint16>(settings.value("mcc", 0).toUInt());
        profile.cellInfo.mnc = static_cast<quint16>(settings.value("mnc", 12).toUInt());
        profile.cellInfo.cellId = settings.value("cellId", 0xA8A8A8Au).toUInt();
        profile.cellInfo.physCellId = static_cast<quint16>(settings.value("physCellId", 123).toUInt());
        profile.cellInfo.trackingAreaCode = static_cast<quint16>(settings.value("tac", 0x6262).toUInt());
    } else {
        profile.cellInfo.type = SuplCodec::CellInfo::Lte; // fallback
    }
    profile.requestAlmanac = settings.value("requestAlmanac", true).toBool();
    profile.requestUtcModel = settings.value("requestUtcModel", true).toBool();
    profile.requestIonosphericModel = settings.value("requestIonosphericModel", true).toBool();
    profile.requestDgpsCorrections = settings.value("requestDgpsCorrections", true).toBool();
    profile.requestReferenceLocation = settings.value("requestReferenceLocation", true).toBool();
    profile.requestReferenceTime = settings.value("requestReferenceTime", true).toBool();
    profile.requestAcquisitionAssistance = settings.value("requestAcquisitionAssistance", true).toBool();
    profile.requestRealTimeIntegrity = settings.value("requestRealTimeIntegrity", true).toBool();
    profile.requestNavigationModel = settings.value("requestNavigationModel", true).toBool();
    m_profile = profile;
    m_suplClient->setProfile(m_profile);

    qInfo() << "AgpsManager: enabled=" << m_enabled << "host=" << host << "port=" << port << "tls=" << useTls
            << "minRequestIntervalMs=" << m_minRequestIntervalMs;
}

void AgpsManager::registerSink(QObject* object)
{
    if (!object)
        return;

    auto sink = qobject_cast<IAgpsAssistance*>(object);
    if (!sink)
        return;

    for (const QPointer<QObject>& existing : m_sinks) {
        if (existing == object)
            return;
    }

    m_sinks.append(QPointer<QObject>(object));
    qInfo() << "AgpsManager: registered assistance sink" << object->metaObject()->className();
}

void AgpsManager::registerCellInfoSource(QObject* object)
{
    if (!object)
        return;
    auto source = qobject_cast<IAgpsCellInfo*>(object);
    if (!source)
        return;
    for (const QPointer<QObject>& existing : m_cellInfoSources) {
        if (existing == object)
            return;
    }
    m_cellInfoSources.append(QPointer<QObject>(object));
    qInfo() << "AgpsManager: registered cell info source" << object->metaObject()->className();
}

void AgpsManager::unregisterSink(QObject* object)
{
    for (int i = m_sinks.size() - 1; i >= 0; --i) {
        if (!m_sinks.at(i) || m_sinks.at(i) == object) {
            m_sinks.removeAt(i);
        }
    }
}

void AgpsManager::requestAssistance()
{
    if (!m_enabled) {
        qDebug() << "AgpsManager: SUPL assistance disabled";
        return;
    }
    if (m_suplClient->host().isEmpty()) {
        qDebug() << "AgpsManager: no SUPL server set";
        return;
    }

    bool hasExternalSink = false;
    for (const QPointer<QObject>& obj : m_sinks) {
        if (!obj)
            continue;
        auto sink = qobject_cast<IAgpsAssistance*>(obj.data());
        if (sink && !sink->handlesSuplInternally()) {
            hasExternalSink = true;
            break;
        }
    }

    if (!hasExternalSink) {
        qDebug() << "AgpsManager: no external AGPS assistance sinks registered";
        return;
    }

    SuplCodec::Profile profile = m_profile;
    for (const QPointer<QObject>& obj : m_cellInfoSources) {
        if (!obj)
            continue;
        auto source = qobject_cast<IAgpsCellInfo*>(obj.data());
        if (source && source->hasCellInfo()) {
            profile.cellInfo = source->cellInfo();
            qDebug() << "AgpsManager: using cell info from" << obj->metaObject()->className();
            break;
        }
    }
    m_suplClient->setProfile(profile);

    if (m_assistanceTtlMs > 0 && m_lastAssistanceAt.isValid()) {
        const qint64 age = m_lastAssistanceAt.msecsTo(QDateTime::currentDateTimeUtc());
        if (age < m_assistanceTtlMs) {
            qDebug() << "AgpsManager: skipping SUPL request, assistance still fresh" << age << "ms";
            return;
        }
    }

    if (m_minRequestIntervalMs > 0 && m_lastRequestAt.isValid()) {
        const qint64 elapsed = m_lastRequestAt.msecsTo(QDateTime::currentDateTimeUtc());
        if (elapsed < m_minRequestIntervalMs) {
            qDebug() << "AgpsManager: skipping SUPL request, min interval not elapsed" << elapsed << "ms";
            return;
        }
    }

    m_lastRequestAt = QDateTime::currentDateTimeUtc();
    m_suplClient->requestAssistance();
}

void AgpsManager::onAssistanceDataReady(const QByteArray& data, const QString& payloadType)
{
    if (data.isEmpty())
        return;
    m_lastAssistanceAt = QDateTime::currentDateTimeUtc();

    bool injected = false;
    for (const QPointer<QObject>& obj : m_sinks) {
        if (!obj)
            continue;
        auto sink = qobject_cast<IAgpsAssistance*>(obj.data());
        if (!sink || sink->handlesSuplInternally())
            continue;
        if (sink->injectAssistanceData(data, payloadType)) {
            injected = true;
        }
    }

    if (!injected) {
        qWarning() << "AgpsManager: assistance data was not injected by any sink" << payloadType;
    }
}

void AgpsManager::onSuplError(const QString& errorString)
{
    qWarning() << "AgpsManager: SUPL error:" << errorString;
}
