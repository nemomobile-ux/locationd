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

#include "suplcodec.h"

#include <QDebug>
#include <functional>

namespace {

class BitWriter {
public:
    void writeBit(bool value)
    {
        if (m_bitPos == 0)
            m_data.append(char(0));
        if (value)
            m_data[m_data.size() - 1] = static_cast<char>(static_cast<quint8>(m_data[m_data.size() - 1]) | (1u << (7 - m_bitPos)));
        m_bitPos = (m_bitPos + 1) % 8;
    }

    void writeBits(quint64 value, int bits)
    {
        for (int i = bits - 1; i >= 0; --i)
            writeBit(((value >> i) & 1u) != 0);
    }

    void alignToOctet()
    {
        while (m_bitPos != 0)
            writeBit(false);
    }

    void writeOctet(quint8 value)
    {
        writeBits(value, 8);
    }

    void writeOctets(const QByteArray& bytes)
    {
        for (int i = 0; i < bytes.size(); ++i)
            writeBits(static_cast<quint8>(bytes.at(i)), 8);
    }

    void writeConstrainedWholeNumber(quint64 value, quint64 min, quint64 max)
    {
        const quint64 range = max - min;
        const int bits = bitsForRange(range);
        writeBits(value - min, bits);
    }

    void writeLengthDeterminant(quint64 length)
    {
        if (length < 128) {
            writeBits(length, 8);
        } else if (length < 16384) {
            writeBits(0x8000 | length, 16);
        } else {
            const quint8 fragments = static_cast<quint8>((length / 16384) & 0xff);
            writeBits(0xC0 | fragments, 8);
        }
    }

    void writeNormallySmallNonNegativeWholeNumber(quint64 value)
    {
        if (value < 64) {
            writeBits(value, 7);
        } else {
            writeBit(true);
            writeLengthDeterminant(value);
        }
    }

    void writeNormallySmallLength(quint64 length)
    {
        if (length <= 64) {
            writeBit(false);
            writeBits(length - 1, 6);
        } else {
            writeBit(true);
            writeLengthDeterminant(length);
        }
    }

    void writeOctetString(const QByteArray& bytes)
    {
        writeLengthDeterminant(static_cast<quint64>(bytes.size()));
        writeOctets(bytes);
    }

    QByteArray data() const { return m_data; }
    int bitCount() const { return m_data.isEmpty() ? 0 : (m_data.size() - 1) * 8 + (m_bitPos == 0 ? 8 : m_bitPos); }

    static int bitsForRange(quint64 range)
    {
        if (range == 0)
            return 0;
        int bits = 0;
        quint64 v = range;
        while (v > 0) {
            ++bits;
            v >>= 1;
        }
        return bits;
    }

private:
    QByteArray m_data;
    int m_bitPos = 0;
};

class BitReader {
public:
    explicit BitReader(const QByteArray& data)
        : m_data(data)
    {
    }

    bool hasBits(int bits) const
    {
        return (m_bitIndex + bits) <= (m_data.size() * 8);
    }

    bool readBit(bool& value)
    {
        if (!hasBits(1))
            return false;
        const int byteIndex = m_bitIndex / 8;
        const int bitInByte = m_bitIndex % 8;
        const quint8 byte = static_cast<quint8>(m_data.at(byteIndex));
        value = (byte & (1u << (7 - bitInByte))) != 0;
        ++m_bitIndex;
        return true;
    }

    bool readBits(quint64& value, int bits)
    {
        value = 0;
        for (int i = 0; i < bits; ++i) {
            bool bit = false;
            if (!readBit(bit))
                return false;
            value = (value << 1) | (bit ? 1u : 0u);
        }
        return true;
    }

    void alignToOctet()
    {
        const int rem = m_bitIndex % 8;
        if (rem != 0)
            m_bitIndex += (8 - rem);
    }

    bool readOctet(quint8& value)
    {
        quint64 v = 0;
        if (!readBits(v, 8))
            return false;
        value = static_cast<quint8>(v);
        return true;
    }

    bool readOctets(QByteArray& bytes, int count)
    {
        bytes.clear();
        bytes.reserve(count);
        for (int i = 0; i < count; ++i) {
            quint8 b = 0;
            if (!readOctet(b))
                return false;
            bytes.append(static_cast<char>(b));
        }
        return true;
    }

    bool readConstrainedWholeNumber(quint64& value, quint64 min, quint64 max)
    {
        const int bits = BitWriter::bitsForRange(max - min);
        quint64 raw = 0;
        if (!readBits(raw, bits))
            return false;
        value = raw + min;
        return true;
    }

    bool readLengthDeterminant(quint64& length)
    {
        quint64 first = 0;
        if (!readBits(first, 8))
            return false;
        if ((first & 0x80) == 0) {
            length = first;
            return true;
        }
        if ((first & 0xC0) == 0x80) {
            quint64 second = 0;
            if (!readBits(second, 8))
                return false;
            length = ((first & 0x3f) << 8) | second;
            return true;
        }
        return false;
    }

    bool readNormallySmallNonNegativeWholeNumber(quint64& value)
    {
        bool large = false;
        if (!readBit(large))
            return false;
        if (!large)
            return readBits(value, 6);
        return readLengthDeterminant(value);
    }

    bool readNormallySmallLength(quint64& length)
    {
        bool large = false;
        if (!readBit(large))
            return false;
        if (!large) {
            quint64 v = 0;
            if (!readBits(v, 6))
                return false;
            length = v + 1;
            return true;
        }
        return readLengthDeterminant(length);
    }

    bool readOctetString(QByteArray& bytes)
    {
        quint64 length = 0;
        if (!readLengthDeterminant(length))
            return false;
        return readOctets(bytes, static_cast<int>(length));
    }

    int bitIndex() const { return m_bitIndex; }

private:
    QByteArray m_data;
    int m_bitIndex = 0;
};

void writeVersion(BitWriter& w, quint8 maj, quint8 min, quint8 servind)
{
    w.writeConstrainedWholeNumber(maj, 0, 255);
    w.writeConstrainedWholeNumber(min, 0, 255);
    w.writeConstrainedWholeNumber(servind, 0, 255);
}

void writeSetId(BitWriter& w, const SuplCodec::SessionId& sid)
{
    w.writeBit(false); // no extension
    if (sid.setIdType == SuplCodec::SessionId::SetIpV4) {
        w.writeConstrainedWholeNumber(5, 0, 5);
        w.writeConstrainedWholeNumber(0, 0, 1); // ipv4Address
        w.writeOctets(sid.setId.left(4).leftJustified(4, '\0'));
    } else if (sid.setIdType == SuplCodec::SessionId::SetIpV6) {
        w.writeConstrainedWholeNumber(5, 0, 5);
        w.writeConstrainedWholeNumber(1, 0, 1); // ipv6Address
        w.writeOctets(sid.setId.left(16).leftJustified(16, '\0'));
    } else {
        QByteArray imsi = sid.setId;
        if (imsi.size() < 3)
            imsi = QByteArray(3, '\0');
        if (imsi.size() > 8)
            imsi = imsi.left(8);
        w.writeConstrainedWholeNumber(3, 0, 5);
        w.writeConstrainedWholeNumber(static_cast<quint64>(imsi.size()), 3, 8);
        w.writeOctets(imsi);
    }
}

void writeSetSessionId(BitWriter& w, const SuplCodec::SessionId& sid)
{
    w.writeConstrainedWholeNumber(sid.setSessionId, 0, 65535);
    writeSetId(w, sid);
}

void writeSlpSessionId(BitWriter& w, const SuplCodec::SessionId& sid)
{
    QByteArray sessionIdBytes = sid.slpSessionId;
    if (sessionIdBytes.size() != 4)
        sessionIdBytes = QByteArray(4, '\0');
    w.writeOctets(sessionIdBytes); // OCTET STRING(SIZE(4)) fixed

    w.writeBit(false); // SLPAddress not extended
    if (sid.slpIdType == SuplCodec::SessionId::Fqdn) {
        w.writeConstrainedWholeNumber(1, 0, 1);
        QByteArray fqdn = sid.slpId;
        if (fqdn.isEmpty())
            fqdn = "localhost";
        if (fqdn.size() > 255)
            fqdn = fqdn.left(255);
        w.writeConstrainedWholeNumber(static_cast<quint64>(fqdn.size()), 1, 255);
        static const QByteArray fqdnAlphabet = "-.0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
        for (char c : fqdn) {
            int idx = fqdnAlphabet.indexOf(c);
            if (idx < 0)
                idx = fqdnAlphabet.indexOf('.');
            if (idx < 0)
                idx = 0;
            w.writeBits(static_cast<quint64>(idx), 6);
        }
    } else {
        w.writeConstrainedWholeNumber(0, 0, 1); // iPAddress
        if (sid.slpIdType == SuplCodec::SessionId::SlpIpV6) {
            w.writeConstrainedWholeNumber(1, 0, 1);
            QByteArray ip = sid.slpId.left(16);
            if (ip.size() < 16)
                ip = ip.leftJustified(16, '\0');
            w.writeOctets(ip);
        } else {
            w.writeConstrainedWholeNumber(0, 0, 1);
            QByteArray ip = sid.slpId.left(4);
            if (ip.size() < 4)
                ip = ip.leftJustified(4, '\0');
            w.writeOctets(ip);
        }
    }
}

void writeSessionId(BitWriter& w, const SuplCodec::SessionId& sid)
{
    w.writeBit(sid.hasSetSessionId);
    w.writeBit(sid.hasSlpSessionId);
    if (sid.hasSetSessionId)
        writeSetSessionId(w, sid);
    if (sid.hasSlpSessionId)
        writeSlpSessionId(w, sid);
}

void writeLocationId(BitWriter& w, const SuplCodec::CellInfo& cell)
{
    SuplCodec::CellInfo c = cell;
    if (c.type != SuplCodec::CellInfo::Lte)
        c.type = SuplCodec::CellInfo::Lte;
    if (c.physCellId > 503)
        c.physCellId = 503;
    c.cellId &= 0x0FFFFFFFu;

    // LocationId ::= SEQUENCE { cellInfo CellInfo, status Status, ... }
    w.writeBit(false); // no extension additions

    // CellInfo CHOICE: extensible. root has 3 alternatives (gsm,wcdma,cdma), range 0..2.
    // Select extension addition ver2-CellInfo-extension (index 0).
    w.writeBit(true);
    w.writeNormallySmallNonNegativeWholeNumber(0);

    BitWriter ext;
    // Ver2-CellInfo-extension CHOICE: extensible, 5 root alternatives (hrpd,umb,lte,wlan,wimax) -> range 0..4.
    // Select lteCell = index 2.
    ext.writeBit(false); // no extension
    ext.writeConstrainedWholeNumber(2, 0, 4);

    // LteCellInformation ::= SEQUENCE { cellGlobalIdEUTRA, physCellId, trackingAreaCode,
    //   rsrpResult OPTIONAL, rsrqResult OPTIONAL, ta OPTIONAL, measResultListEUTRA OPTIONAL, ... }
    ext.writeBit(false); // no extension additions
    ext.writeBit(false); // rsrpResult absent
    ext.writeBit(false); // rsrqResult absent
    ext.writeBit(false); // ta absent
    ext.writeBit(false); // measResultListEUTRA absent

    // CellGlobalIdEUTRA ::= SEQUENCE { plmn-Identity, cellIdentity, ... }
    ext.writeBit(false); // no extension additions
    // PLMN-Identity ::= SEQUENCE { mcc OPTIONAL, mnc }
    ext.writeBit(false); // mcc absent
    int mnc = static_cast<int>(c.mnc);
    if (mnc < 0)
        mnc = 0;
    if (mnc > 999)
        mnc = 999;
    const bool threeDigitMnc = mnc > 99;
    if (threeDigitMnc) {
        ext.writeConstrainedWholeNumber(3, 2, 3);
        ext.writeConstrainedWholeNumber((mnc / 100) % 10, 0, 9);
        ext.writeConstrainedWholeNumber((mnc / 10) % 10, 0, 9);
        ext.writeConstrainedWholeNumber(mnc % 10, 0, 9);
    } else {
        ext.writeConstrainedWholeNumber(2, 2, 3);
        ext.writeConstrainedWholeNumber((mnc / 10) % 10, 0, 9);
        ext.writeConstrainedWholeNumber(mnc % 10, 0, 9);
    }
    // CellIdentity ::= BIT STRING(SIZE(28))
    ext.writeBits(c.cellId, 28);

    // PhysCellId ::= INTEGER(0..503)
    ext.writeConstrainedWholeNumber(c.physCellId, 0, 503);
    // TrackingAreaCode ::= BIT STRING(SIZE(16))
    ext.writeBits(c.trackingAreaCode & 0xffffu, 16);

    w.writeOctetString(ext.data());

    // Status ENUMERATED { stale(0), current(1), unknown(2), ... }
    w.writeBit(false);
    w.writeConstrainedWholeNumber(0, 0, 2); // stale
}

void writePosTechnology(BitWriter& w)
{
    w.writeBit(false); // no extension additions
    w.writeBit(true); // agpsSETassisted
    w.writeBit(true); // agpsSETBased
    w.writeBit(true); // autonomousGPS
    w.writeBit(false); // aFLT
    w.writeBit(false); // eCID
    w.writeBit(false); // eOTD
    w.writeBit(false); // oTDOA
}

void writePosProtocol(BitWriter& w)
{
    w.writeBit(true); // extension bit (ver2-PosProtocol-extension present)
    w.writeBit(false); // tia801
    w.writeBit(true); // rrlp
    w.writeBit(false); // rrc

    // Extension additions bitmap: 1 addition
    w.writeNormallySmallLength(1);
    w.writeBit(true); // ver2-PosProtocol-extension present

    BitWriter ext;
    // Ver2-PosProtocol-extension: extensible, 4 optional root fields
    ext.writeBit(false); // extension bit (no extension additions)
    ext.writeBit(true); // posProtocolVersionRRLP present
    ext.writeBit(false); // posProtocolVersionRRC absent
    ext.writeBit(false); // posProtocolVersionTIA801 absent
    ext.writeBit(true); // posProtocolVersionLPP present
    ext.writeBit(true); // lpp
    auto writeVer3gpp = [&ext](quint8 maj, quint8 tech, quint8 ed) {
        ext.writeBit(false); // no extensions
        ext.writeConstrainedWholeNumber(maj, 0, 255);
        ext.writeConstrainedWholeNumber(tech, 0, 255);
        ext.writeConstrainedWholeNumber(ed, 0, 255);
    };
    writeVer3gpp(1, 1, 0);
    writeVer3gpp(1, 1, 0);
    w.writeLengthDeterminant(static_cast<quint64>(ext.data().size()));
    w.writeOctets(ext.data());
}

static void writePosProtocolDefault(BitWriter& w)
{
    w.writeBit(true); // extension bit (ver2-PosProtocol-extension present)
    w.writeBit(false); // tia801
    w.writeBit(true); // rrlp
    w.writeBit(false); // rrc

    w.writeNormallySmallLength(1);
    w.writeBit(true); // ver2-PosProtocol-extension present

    BitWriter ext;
    ext.writeBit(false); // extension bit
    ext.writeBit(true); // posProtocolVersionRRLP present
    ext.writeBit(false); // posProtocolVersionRRC absent
    ext.writeBit(false); // posProtocolVersionTIA801 absent
    ext.writeBit(true); // posProtocolVersionLPP present
    ext.writeBit(true); // lpp
    auto writeVer3gpp = [&ext](quint8 maj, quint8 tech, quint8 ed) {
        ext.writeBit(false);
        ext.writeConstrainedWholeNumber(maj, 0, 255);
        ext.writeConstrainedWholeNumber(tech, 0, 255);
        ext.writeConstrainedWholeNumber(ed, 0, 255);
    };
    writeVer3gpp(1, 1, 0);
    writeVer3gpp(1, 1, 0);
    w.writeLengthDeterminant(static_cast<quint64>(ext.data().size()));
    w.writeOctets(ext.data());
}

void writeSetCapabilities(BitWriter& w)
{
    w.writeBit(true); // extension bit (ver2-SETCapabilities-extension present)
    writePosTechnology(w);
    w.writeConstrainedWholeNumber(0, 0, 2); // agpsSETassistedPreferred
    writePosProtocolDefault(w);

    w.writeNormallySmallLength(1);
    w.writeBit(true); // ver2-SETCapabilities-extension present

    BitWriter ext;
    ext.writeBit(false); // extension bit
    ext.writeBit(false); // serviceCapabilities absent
    w.writeLengthDeterminant(static_cast<quint64>(ext.data().size()));
    w.writeOctets(ext.data());
}

void writeSuplStartBody(BitWriter& w, const SuplCodec::Profile& profile)
{
    w.writeBit(false); // extension bit (no extension additions)
    w.writeBit(false); // qoP absent
    writeSetCapabilities(w);
    writeLocationId(w, profile.cellInfo);
}

void writeSuplResponseBody(BitWriter& w)
{
    // SUPLRESPONSE ::= SEQUENCE { posMethod PosMethod, sLPAddress SLPAddress OPTIONAL, SETAuthKey SETAuthKey OPTIONAL, keyIdentity4 KeyIdentity4 OPTIONAL, ..., ver2-SUPL-RESPONSE-extension OPTIONAL }
    w.writeBit(false); // extension bit (no extension additions)
    w.writeBit(false); // sLPAddress absent
    w.writeBit(false); // SETAuthKey absent
    w.writeBit(false); // keyIdentity4 absent

    // PosMethod extensible ENUMERATED. agpsSETassisted = 0
    w.writeBit(false); // not extended
    w.writeConstrainedWholeNumber(0, 0, 9);
}

void writeSuplPosInitBody(BitWriter& w, const SuplCodec::Profile& profile)
{
    w.writeBit(false); // extension bit (no extension additions)
    w.writeBit(true); // requestedAssistData present
    w.writeBit(false); // position absent
    w.writeBit(false); // sUPLPOS absent
    w.writeBit(false); // ver absent

    writeSetCapabilities(w);

    // RequestedAssistData: extensible, 1 optional (navigationModelData)
    w.writeBit(false); // extension bit (no extension additions)
    w.writeBit(false); // navigationModelData absent
    w.writeBit(profile.requestAlmanac);
    w.writeBit(profile.requestUtcModel);
    w.writeBit(profile.requestIonosphericModel);
    w.writeBit(profile.requestDgpsCorrections);
    w.writeBit(profile.requestReferenceLocation);
    w.writeBit(profile.requestReferenceTime);
    w.writeBit(profile.requestAcquisitionAssistance);
    w.writeBit(profile.requestRealTimeIntegrity);
    w.writeBit(profile.requestNavigationModel);

    writeLocationId(w, profile.cellInfo);
}

void writeSuplPosBody(BitWriter& w, const QList<QByteArray>& lppPayloads)
{
    // SUPLPOS: extensible, 1 optional root field (velocity)
    w.writeBit(false); // extension bit (no extension additions)
    w.writeBit(false); // velocity absent

    // PosPayLoad CHOICE: extensible, 3 root alternatives, extension addition ver2-PosPayLoad-extension (index 0)
    w.writeBit(true); // extension
    w.writeNormallySmallNonNegativeWholeNumber(0);

    BitWriter ext;
    // Ver2-PosPayLoad-extension: extensible, 2 optional root fields
    const bool hasLpp = !lppPayloads.isEmpty();
    ext.writeBit(false); // extension bit (no extension additions)
    ext.writeBit(hasLpp); // lPPPayload present
    ext.writeBit(false); // tIA801Payload absent

    if (hasLpp) {
        const int count = qMin(lppPayloads.size(), 3);
        ext.writeConstrainedWholeNumber(static_cast<quint64>(count), 1, 3);
        for (int i = 0; i < count; ++i) {
            QByteArray lpp = lppPayloads.at(i);
            if (lpp.isEmpty())
                lpp = QByteArray(1, '\0');
            if (lpp.size() > 60000)
                lpp = lpp.left(60000);
            ext.writeConstrainedWholeNumber(static_cast<quint64>(lpp.size()), 1, 60000);
            ext.writeOctets(lpp);
        }
    }

    w.writeOctetString(ext.data());
}

void writeSuplPosAckBody(BitWriter& w)
{
    writeSuplPosBody(w, QList<QByteArray> { QByteArray::fromHex("920800") });
}

void writeSuplEndBody(BitWriter& w, bool withStatus, int statusCode)
{
    w.writeBit(false); // extension bit (no extension additions)
    w.writeBit(false); // position absent
    w.writeBit(withStatus); // statusCode present
    w.writeBit(false); // ver absent

    if (withStatus) {
        w.writeBit(false); // StatusCode not extended
        const quint64 code = static_cast<quint64>(qBound(0, statusCode, 30));
        w.writeConstrainedWholeNumber(code, 0, 30);
    }
}

QByteArray encodeUlpMessage(SuplCodec::UlpMessageType type, const SuplCodec::SessionId& sessionId,
    const std::function<void(BitWriter&)>& bodyWriter)
{
    auto buildWithLength = [&](quint16 length) -> QByteArray {
        BitWriter w;
        w.writeConstrainedWholeNumber(length, 0, 65535);
        writeVersion(w, 2, 0, 6);
        writeSessionId(w, sessionId);

        int rootIndex = 0;
        switch (type) {
        case SuplCodec::UlpMessageType::MsSUPLINIT:
            rootIndex = 0;
            break;
        case SuplCodec::UlpMessageType::MsSUPLSTART:
            rootIndex = 1;
            break;
        case SuplCodec::UlpMessageType::MsSUPLRESPONSE:
            rootIndex = 2;
            break;
        case SuplCodec::UlpMessageType::MsSUPLPOSINIT:
            rootIndex = 3;
            break;
        case SuplCodec::UlpMessageType::MsSUPLPOS:
            rootIndex = 4;
            break;
        case SuplCodec::UlpMessageType::MsSUPLEND:
            rootIndex = 5;
            break;
        default:
            rootIndex = 1;
            break;
        }
        w.writeBit(false); // no extension
        w.writeConstrainedWholeNumber(static_cast<quint64>(rootIndex), 0, 7);

        bodyWriter(w);
        return w.data();
    };

    QByteArray tmp = buildWithLength(0);
    tmp = buildWithLength(static_cast<quint16>(tmp.size()));
    return tmp;
}

bool decodeVersion(BitReader& r, quint8& maj, quint8& min, quint8& servind)
{
    quint64 v = 0;
    if (!r.readConstrainedWholeNumber(v, 0, 255))
        return false;
    maj = static_cast<quint8>(v);
    if (!r.readConstrainedWholeNumber(v, 0, 255))
        return false;
    min = static_cast<quint8>(v);
    if (!r.readConstrainedWholeNumber(v, 0, 255))
        return false;
    servind = static_cast<quint8>(v);
    return true;
}

bool decodeSessionId(BitReader& r, SuplCodec::SessionId& sid)
{
    bool hasSet = false, hasSlp = false;
    if (!r.readBit(hasSet))
        return false;
    if (!r.readBit(hasSlp))
        return false;
    sid.hasSetSessionId = hasSet;
    sid.hasSlpSessionId = hasSlp;
    if (hasSet) {
        quint64 sessionId = 0;
        if (!r.readConstrainedWholeNumber(sessionId, 0, 65535))
            return false;
        sid.setSessionId = static_cast<quint16>(sessionId);
        sid.hasSetId = true;

        bool ext = false;
        if (!r.readBit(ext))
            return false;
        quint64 idx = 0;
        if (!ext) {
            if (!r.readConstrainedWholeNumber(idx, 0, 5))
                return false;
            if (idx == 3) {
                sid.setIdType = SuplCodec::SessionId::Imsi;
                quint64 len = 0;
                if (!r.readConstrainedWholeNumber(len, 3, 8))
                    return false;
                r.readOctets(sid.setId, static_cast<int>(len));
            } else if (idx == 5) {
                quint64 ipIdx = 0;
                if (!r.readConstrainedWholeNumber(ipIdx, 0, 1))
                    return false;
                sid.setIdType = ipIdx == 0 ? SuplCodec::SessionId::SetIpV4 : SuplCodec::SessionId::SetIpV6;
                r.readOctets(sid.setId, ipIdx == 0 ? 4 : 16);
            } else if (idx == 0 || idx == 1) {
                quint64 len = 0;
                r.readConstrainedWholeNumber(len, 1, 8);
                QByteArray b;
                r.readOctets(b, static_cast<int>(len));
            } else if (idx == 2) {
                quint64 bits = 0;
                r.readBits(bits, 34);
            } else if (idx == 4) {
                quint64 len = 0;
                r.readLengthDeterminant(len);
                QByteArray b;
                r.readOctets(b, static_cast<int>(len));
            }
        } else {
            QByteArray b;
            r.readOctetString(b);
        }
    }
    if (hasSlp) {
        QByteArray slpSess;
        if (!r.readOctets(slpSess, 4))
            return false;
        sid.slpSessionId = slpSess;
        bool ext = false;
        if (!r.readBit(ext))
            return false;
        quint64 idx = 0;
        if (!r.readConstrainedWholeNumber(idx, 0, 1))
            return false;
        if (idx == 0) {
            quint64 ipIdx = 0;
            if (!r.readConstrainedWholeNumber(ipIdx, 0, 1))
                return false;
            sid.slpIdType = ipIdx == 0 ? SuplCodec::SessionId::SlpIpV4 : SuplCodec::SessionId::SlpIpV6;
            r.readOctets(sid.slpId, ipIdx == 0 ? 4 : 16);
        } else {
            sid.slpIdType = SuplCodec::SessionId::Fqdn;
            quint64 len = 0;
            if (!r.readConstrainedWholeNumber(len, 1, 255))
                return false;
            static const char fqdnAlphabet[] = "-.0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
            sid.slpId.clear();
            for (quint64 i = 0; i < len; ++i) {
                quint64 ch = 0;
                if (!r.readBits(ch, 6))
                    return false;
                sid.slpId.append(ch < 64 ? fqdnAlphabet[ch] : '?');
            }
        }
    }
    return true;
}

} // namespace

namespace SuplCodec {

QByteArray buildSuplStart(const SessionId& sessionId, const Profile& profile)
{
    return encodeUlpMessage(UlpMessageType::MsSUPLSTART, sessionId, [&profile](BitWriter& w) {
        writeSuplStartBody(w, profile);
    });
}

QByteArray buildSuplResponse(const SessionId& sessionId)
{
    return encodeUlpMessage(UlpMessageType::MsSUPLRESPONSE, sessionId, writeSuplResponseBody);
}

QByteArray buildSuplPosInit(const SessionId& sessionId, const Profile& profile)
{
    return encodeUlpMessage(UlpMessageType::MsSUPLPOSINIT, sessionId, [&profile](BitWriter& w) {
        writeSuplPosInitBody(w, profile);
    });
}

QByteArray buildSuplPos(const SessionId& sessionId, const QList<QByteArray>& lppPayloads)
{
    return encodeUlpMessage(UlpMessageType::MsSUPLPOS, sessionId, [lppPayloads](BitWriter& w) {
        writeSuplPosBody(w, lppPayloads);
    });
}

QByteArray buildSuplPosAck(const SessionId& sessionId)
{
    return encodeUlpMessage(UlpMessageType::MsSUPLPOS, sessionId, writeSuplPosAckBody);
}

QByteArray buildSuplEnd(const SessionId& sessionId, bool withStatus, int statusCode)
{
    return encodeUlpMessage(UlpMessageType::MsSUPLEND, sessionId, [withStatus, statusCode](BitWriter& w) {
        writeSuplEndBody(w, withStatus, statusCode);
    });
}

DecodedPdu decodePdu(const QByteArray& data)
{
    DecodedPdu out;
    out.raw = data;
    BitReader r(data);

    quint64 length = 0;
    if (!r.readConstrainedWholeNumber(length, 0, 65535))
        return out;
    out.length = static_cast<quint16>(length);

    quint8 maj = 0, min = 0, serv = 0;
    if (!decodeVersion(r, maj, min, serv))
        return out;
    out.major = maj;
    out.minor = min;
    out.servind = serv;

    if (!decodeSessionId(r, out.sessionId))
        return out;

    bool extChoice = false;
    if (!r.readBit(extChoice))
        return out;
    quint64 msgIdx = 0;
    if (extChoice) {
        if (!r.readNormallySmallNonNegativeWholeNumber(msgIdx))
            return out;
        out.valid = true;
        out.messageType = UlpMessageType::Unknown;
        return out;
    }
    if (!r.readConstrainedWholeNumber(msgIdx, 0, 7))
        return out;

    switch (msgIdx) {
    case 0:
        out.messageType = UlpMessageType::MsSUPLINIT;
        break;
    case 1:
        out.messageType = UlpMessageType::MsSUPLSTART;
        break;
    case 2:
        out.messageType = UlpMessageType::MsSUPLRESPONSE;
        break;
    case 3:
        out.messageType = UlpMessageType::MsSUPLPOSINIT;
        break;
    case 4:
        out.messageType = UlpMessageType::MsSUPLPOS;
        break;
    case 5:
        out.messageType = UlpMessageType::MsSUPLEND;
        break;
    default:
        out.messageType = UlpMessageType::Unknown;
        break;
    }

    if (out.messageType == UlpMessageType::MsSUPLPOS) {
        bool hasExt = false, hasVelocity = false;
        if (r.readBit(hasExt) && r.readBit(hasVelocity)) {
            if (hasExt) {
                // skip extension additions bitmap - we only expect none relevant
                quint64 bitmapLen = 0;
                if (r.readNormallySmallLength(bitmapLen)) {
                    for (quint64 i = 0; i < bitmapLen; ++i) {
                        bool b = false;
                        r.readBit(b);
                    }
                }
            }
            bool payloadExt = false;
            if (r.readBit(payloadExt)) {
                if (payloadExt) {
                    quint64 extIdx = 0;
                    if (r.readNormallySmallNonNegativeWholeNumber(extIdx) && extIdx == 0) {
                        QByteArray extBytes;
                        if (r.readOctetString(extBytes)) {
                            BitReader er(extBytes);
                            bool ext2 = false, hasLpp = false, hasTia = false;
                            if (er.readBit(ext2) && er.readBit(hasLpp) && er.readBit(hasTia)) {
                                if (ext2) {
                                    quint64 bm = 0;
                                    if (er.readNormallySmallLength(bm)) {
                                        for (quint64 i = 0; i < bm; ++i) {
                                            bool b = false;
                                            er.readBit(b);
                                        }
                                    }
                                }
                                if (hasLpp) {
                                    quint64 count = 0;
                                    if (er.readConstrainedWholeNumber(count, 1, 3)) {
                                        for (quint64 i = 0; i < count; ++i) {
                                            quint64 len = 0;
                                            if (!er.readConstrainedWholeNumber(len, 1, 60000))
                                                break;
                                            QByteArray lpp;
                                            if (!er.readOctets(lpp, static_cast<int>(len)))
                                                break;
                                            out.lppPayloads.append(lpp);
                                        }
                                    }
                                }
                            }
                        }
                    } else {
                        // unknown extension addition - consume as open type
                        QByteArray skip;
                        r.readOctetString(skip);
                    }
                } else {
                    quint64 rootIdx = 0;
                    if (r.readConstrainedWholeNumber(rootIdx, 0, 2)) {
                        quint64 len = 0;
                        if (r.readConstrainedWholeNumber(len, 1, 8192)) {
                            QByteArray payload;
                            if (r.readOctets(payload, static_cast<int>(len))) {
                                out.posPayload = payload;
                                out.posPayloadType = static_cast<int>(rootIdx);
                            }
                        }
                    }
                }
            }
        }
    }

    if (out.messageType == UlpMessageType::MsSUPLEND) {
        bool hasExt = false, hasPos = false, hasStatus = false, hasVer = false;
        if (r.readBit(hasExt) && r.readBit(hasPos) && r.readBit(hasStatus) && r.readBit(hasVer)) {
            if (hasExt) {
                quint64 bm = 0;
                if (r.readNormallySmallLength(bm)) {
                    for (quint64 i = 0; i < bm; ++i) {
                        bool b = false;
                        r.readBit(b);
                    }
                }
            }
            if (!hasPos && hasStatus) {
                bool statusExt = false;
                if (r.readBit(statusExt) && !statusExt) {
                    quint64 code = 0;
                    if (r.readConstrainedWholeNumber(code, 0, 30)) {
                        out.statusCode = static_cast<int>(code);
                        out.isError = true;
                    }
                }
            }
        }
    }

    out.valid = true;
    return out;
}

} // namespace SuplCodec
