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

#include "ubxcodec.h"

#include <QtGlobal>

namespace UbxCodec {

QByteArray buildFrame(quint8 cls, quint8 id, const QByteArray& payload)
{
    QByteArray frame;
    frame.reserve(8 + payload.size());
    frame.append(static_cast<char>(0xB5));
    frame.append(static_cast<char>(0x62));
    frame.append(static_cast<char>(cls));
    frame.append(static_cast<char>(id));
    const quint16 len = static_cast<quint16>(qMin(payload.size(), 65535));
    frame.append(static_cast<char>(len & 0xff));
    frame.append(static_cast<char>((len >> 8) & 0xff));
    frame.append(payload.left(len));

    quint8 ckA = 0;
    quint8 ckB = 0;
    for (int i = 2; i < frame.size(); ++i) {
        ckA = static_cast<quint8>(ckA + static_cast<quint8>(frame.at(i)));
        ckB = static_cast<quint8>(ckB + ckA);
    }
    frame.append(static_cast<char>(ckA));
    frame.append(static_cast<char>(ckB));
    return frame;
}

QList<QByteArray> extractFrames(const QByteArray& data)
{
    QList<QByteArray> frames;
    int i = 0;
    while (i + 8 <= data.size()) {
        if (static_cast<quint8>(data.at(i)) != 0xB5 || static_cast<quint8>(data.at(i + 1)) != 0x62) {
            ++i;
            continue;
        }
        const quint16 len = static_cast<quint8>(data.at(i + 4))
            | (static_cast<quint16>(static_cast<quint8>(data.at(i + 5))) << 8);
        const int total = 6 + len + 2;
        if (i + total > data.size())
            break;
        const QByteArray frame = data.mid(i, total);
        quint8 ckA = 0;
        quint8 ckB = 0;
        for (int j = 2; j < frame.size() - 2; ++j) {
            ckA = static_cast<quint8>(ckA + static_cast<quint8>(frame.at(j)));
            ckB = static_cast<quint8>(ckB + ckA);
        }
        const quint8 gotA = static_cast<quint8>(frame.at(frame.size() - 2));
        const quint8 gotB = static_cast<quint8>(frame.at(frame.size() - 1));
        if (ckA == gotA && ckB == gotB) {
            frames.append(frame);
            i += total;
        } else {
            ++i;
        }
    }
    return frames;
}

bool isUbxFrame(const QByteArray& data)
{
    return !extractFrames(data).isEmpty();
}


QByteArray buildMgaIniTimeUtc(const QDateTime& utc)
{
    // UBX-MGA-INI-TIME_UTC (class 0x13, id 0x40), payload 24 bytes.
    // See u-blox integration manual (MGA). This provides a coarse UTC time seed.
    const QDateTime t = utc.toUTC();
    if (!t.isValid())
        return QByteArray();

    QByteArray p;
    p.resize(24);
    p.fill('\0');
    auto putU1 = [&p](int off, quint8 v) { p[off] = static_cast<char>(v); };
    auto putI1 = [&p](int off, qint8 v) { p[off] = static_cast<char>(v); };
    auto putU2 = [&p](int off, quint16 v) { p[off] = static_cast<char>(v & 0xff); p[off + 1] = static_cast<char>((v >> 8) & 0xff); };
    auto putU4 = [&p](int off, quint32 v) {
        p[off] = static_cast<char>(v & 0xff);
        p[off + 1] = static_cast<char>((v >> 8) & 0xff);
        p[off + 2] = static_cast<char>((v >> 16) & 0xff);
        p[off + 3] = static_cast<char>((v >> 24) & 0xff);
    };

    putU1(0, 0x10); // type: UTC time
    putU1(1, 0x00); // version
    putU1(2, 0x00); // ref: none / external
    putI1(3, 0);    // leapSecs unknown
    putU2(4, static_cast<quint16>(t.date().year()));
    putU1(6, static_cast<quint8>(t.date().month()));
    putU1(7, static_cast<quint8>(t.date().day()));
    putU1(8, static_cast<quint8>(t.time().hour()));
    putU1(9, static_cast<quint8>(t.time().minute()));
    putU1(10, static_cast<quint8>(t.time().second()));
    putU1(11, 0x00); // reserved1
    putU4(12, 0);    // ns
    putU2(16, 10);   // tAccS (coarse)
    putU2(18, 0);    // reserved2
    putU4(20, 0);    // tAccNs

    return buildFrame(0x13, 0x40, p);
}
} // namespace UbxCodec
