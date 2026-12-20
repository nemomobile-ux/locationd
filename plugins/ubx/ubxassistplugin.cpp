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

#include "ubxassistplugin.h"
#include "ubxcodec.h"

#include <QDateTime>
#include <QDebug>
#include <QSettings>
#include <fcntl.h>
#include <unistd.h>

UbxAssistPlugin::UbxAssistPlugin(QObject* parent)
    : QObject(parent)
{
    loadConfig();
    if (m_devicePath.isEmpty() || !m_allowInjection)
        return;

    int flags = O_NONBLOCK | O_RDWR;
    m_fd = ::open(m_devicePath.toLocal8Bit().constData(), flags);
    if (m_fd < 0) {
        flags = O_NONBLOCK | O_WRONLY;
        m_fd = ::open(m_devicePath.toLocal8Bit().constData(), flags);
    }
    if (m_fd < 0) {
        qWarning() << "UbxAssistPlugin: cannot open" << m_devicePath;
    } else {
        qInfo() << "UbxAssistPlugin: opened" << m_devicePath << "format=" << m_injectionFormat;
    }
}

UbxAssistPlugin::~UbxAssistPlugin()
{
    if (m_fd >= 0)
        ::close(m_fd);
}

void UbxAssistPlugin::loadConfig()
{
    const QString configPath = qEnvironmentVariable("LOCATIOND_UBX_CONFIG", "/etc/locationd/ubx.conf");
    QSettings settings(configPath, QSettings::IniFormat);
    m_devicePath = settings.value("device", m_devicePath).toString();
    m_allowInjection = settings.value("allowAssistanceInjection", m_allowInjection).toBool();
    m_injectionFormat = settings.value("assistanceInjectionFormat", m_injectionFormat).toString().toLower();
    m_seedTime = settings.value("seedTime", m_seedTime).toBool();

    bool ok = false;
    const uint cls = settings.value("ubxClass", QStringLiteral("0x13")).toString().toUInt(&ok, 0);
    if (ok)
        m_ubxClass = static_cast<quint8>(cls & 0xff);
    ok = false;
    const uint id = settings.value("ubxId", QStringLiteral("0x00")).toString().toUInt(&ok, 0);
    if (ok)
        m_ubxId = static_cast<quint8>(id & 0xff);
}

bool UbxAssistPlugin::injectAssistanceData(const QByteArray& data)
{
    return injectAssistanceData(data, QStringLiteral("raw"));
}

bool UbxAssistPlugin::writeChunks(const QList<QByteArray>& chunks)
{
    if (m_fd < 0)
        return false;
    for (const QByteArray& chunk : chunks) {
        const ssize_t written = ::write(m_fd, chunk.constData(), chunk.size());
        if (written != chunk.size()) {
            qWarning() << "UbxAssistPlugin: failed to write assistance data to" << m_devicePath;
            return false;
        }
    }
    return true;
}

bool UbxAssistPlugin::injectAssistanceData(const QByteArray& data, const QString& payloadType)
{
    if (data.isEmpty() || !m_allowInjection)
        return false;
    if (m_fd < 0) {
        qWarning() << "UbxAssistPlugin: cannot inject assistance data, device not open";
        return false;
    }

    QList<QByteArray> chunks;
    if (m_injectionFormat == QStringLiteral("ubx")) {
        if (m_seedTime) {
            const QByteArray timeSeed = UbxCodec::buildMgaIniTimeUtc(QDateTime::currentDateTimeUtc());
            if (!timeSeed.isEmpty())
                chunks << timeSeed;
        }
        const QList<QByteArray> frames = UbxCodec::extractFrames(data);
        if (!frames.isEmpty()) {
            chunks << frames;
        } else {
            // If payload is not already UBX-framed (e.g. raw LPP), only wrap when explicitly configured.
            // Default class/id is MGA; for non-MGA payloads this may be ignored by receiver.
            chunks << UbxCodec::buildFrame(m_ubxClass, m_ubxId, data);
        }
    } else {
        chunks << data;
    }

    if (!writeChunks(chunks))
        return false;

    qInfo() << "UbxAssistPlugin: injected" << data.size() << "bytes of" << payloadType
            << "as" << m_injectionFormat << "chunks=" << chunks.size() << "to" << m_devicePath;
    return true;
}
