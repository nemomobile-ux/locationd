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

#ifndef SUPLCODEC_H
#define SUPLCODEC_H

#include <QByteArray>
#include <QList>
#include <QString>

namespace SuplCodec {

struct SessionId {
    bool hasSetSessionId = false;
    quint16 setSessionId = 0;
    bool hasSetId = false;
    QByteArray setId; // raw bytes for IMSI/IP; simplified
    enum SetIdType { NoSetId,
        Imsi,
        SetIpV4,
        SetIpV6 } setIdType = NoSetId;

    bool hasSlpSessionId = false;
    QByteArray slpSessionId; // 4 bytes
    QByteArray slpId; // FQDN or IP
    enum SlpIdType { NoSlpId,
        SlpIpV4,
        SlpIpV6,
        Fqdn } slpIdType = NoSlpId;
};

struct CellInfo {
    enum Type { NoCell,
        Lte } type = Lte;
    quint16 mcc = 0;
    quint16 mnc = 12;
    quint32 cellId = 0xA8A8A8A; // 28-bit EUTRA cell identity
    quint16 physCellId = 123;
    quint16 trackingAreaCode = 0x6262;
    bool hasMcc = false;
};

struct Profile {
    CellInfo cellInfo;
    bool requestAlmanac = true;
    bool requestUtcModel = true;
    bool requestIonosphericModel = true;
    bool requestDgpsCorrections = true;
    bool requestReferenceLocation = true;
    bool requestReferenceTime = true;
    bool requestAcquisitionAssistance = true;
    bool requestRealTimeIntegrity = true;
    bool requestNavigationModel = true;
};

enum class UlpMessageType {
    Unknown,
    MsSUPLINIT,
    MsSUPLSTART,
    MsSUPLRESPONSE,
    MsSUPLPOSINIT,
    MsSUPLPOS,
    MsSUPLEND,
};

struct DecodedPdu {
    bool valid = false;
    quint16 length = 0;
    quint8 major = 0;
    quint8 minor = 0;
    quint8 servind = 0;
    SessionId sessionId;
    UlpMessageType messageType = UlpMessageType::Unknown;
    QByteArray raw;
    QByteArray posPayload; // for SUPLPOS, extracted payload bytes (LPP/RRLP etc)
    int posPayloadType = -1; // 0=tia801,1=rrlp,2=rrc, ver2 extension LPP handled separately
    QList<QByteArray> lppPayloads;
    bool isError = false;
    int statusCode = -1;
};

QByteArray buildSuplStart(const SessionId& sessionId, const Profile& profile = Profile());
QByteArray buildSuplResponse(const SessionId& sessionId);
QByteArray buildSuplPosInit(const SessionId& sessionId, const Profile& profile = Profile());
QByteArray buildSuplPos(const SessionId& sessionId, const QList<QByteArray>& lppPayloads);
QByteArray buildSuplPosAck(const SessionId& sessionId);
QByteArray buildSuplEnd(const SessionId& sessionId, bool withStatus = false, int statusCode = 0);

DecodedPdu decodePdu(const QByteArray& data);

} // namespace SuplCodec

#endif // SUPLCODEC_H
