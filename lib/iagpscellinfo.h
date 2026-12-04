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

#ifndef IAGPSCELLINFO_H
#define IAGPSCELLINFO_H

#include "suplcodec.h"
#include <QObject>

class IAgpsCellInfo {
public:
    virtual ~IAgpsCellInfo() { }
    virtual bool hasCellInfo() const = 0;
    virtual SuplCodec::CellInfo cellInfo() const = 0;
};

#define IAgpsCellInfo_iid "org.nemomobile.locationd.IAgpsCellInfo"
Q_DECLARE_INTERFACE(IAgpsCellInfo, IAgpsCellInfo_iid)

#endif // IAGPSCELLINFO_H
