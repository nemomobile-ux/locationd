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

#ifndef UBXASSISTPLUGIN_H
#define UBXASSISTPLUGIN_H

#include "iagpsassistance.h"
#include <QObject>
#include <QString>

class UbxAssistPlugin : public QObject, public IAgpsAssistance {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.nemomobile.locationd.IAgpsAssistance")
    Q_INTERFACES(IAgpsAssistance)

public:
    explicit UbxAssistPlugin(QObject* parent = nullptr);
    ~UbxAssistPlugin() override;

    bool injectAssistanceData(const QByteArray& data) override;
    bool injectAssistanceData(const QByteArray& data, const QString& payloadType) override;
    bool handlesSuplInternally() const override { return false; }

private:
    void loadConfig();
    bool writeChunks(const QList<QByteArray>& chunks);

    QString m_devicePath = QStringLiteral("/dev/ttyACM0");
    QString m_injectionFormat = QStringLiteral("ubx"); // ubx or raw
    quint8 m_ubxClass = 0x13;
    quint8 m_ubxId = 0x00;
    int m_fd = -1;
    bool m_allowInjection = true;
    bool m_seedTime = true;
};

#endif // UBXASSISTPLUGIN_H
