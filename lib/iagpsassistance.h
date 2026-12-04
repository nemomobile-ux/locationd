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

#ifndef IAGPSASSISTANCE_H
#define IAGPSASSISTANCE_H

#include <QByteArray>
#include <QObject>

class IAgpsAssistance {
public:
    virtual ~IAgpsAssistance() { }

    // Inject assistance payload received from SUPL/AGPS flow into device-specific transport.
    // The payload format is device/protocol specific (e.g. RRLP/LPP wrapper, UBX-AID, raw bytes).
    virtual bool injectAssistanceData(const QByteArray& data) = 0;

    // Extended injection with payload type hint ("lpp", "rrlp", "raw", etc.).
    virtual bool injectAssistanceData(const QByteArray& data, const QString& payloadType)
    {
        Q_UNUSED(payloadType);
        return injectAssistanceData(data);
    }

    // Device handles SUPL internally (modem/firmware stack). Generic SUPL client should not
    // push assistance data to it.
    virtual bool handlesSuplInternally() const { return false; }
};

#define IAgpsAssistance_iid "org.nemomobile.locationd.IAgpsAssistance"
Q_DECLARE_INTERFACE(IAgpsAssistance, IAgpsAssistance_iid)

#endif // IAGPSASSISTANCE_H
