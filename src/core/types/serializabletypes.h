/***************************************************************************
**                                                                        **
**  Polyphone, a soundfont editor                                         **
**  Copyright (C) 2013-2024 Davy Triponney                                **
**                                                                        **
**  This program is free software: you can redistribute it and/or modify  **
**  it under the terms of the GNU General Public License as published by  **
**  the Free Software Foundation, either version 3 of the License, or     **
**  (at your option) any later version.                                   **
**                                                                        **
**  This program is distributed in the hope that it will be useful,       **
**  but WITHOUT ANY WARRANTY; without even the implied warranty of        **
**  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the          **
**  GNU General Public License for more details.                          **
**                                                                        **
**  You should have received a copy of the GNU General Public License     **
**  along with this program. If not, see http://www.gnu.org/licenses/.    **
**                                                                        **
****************************************************************************
**           Author: Davy Triponney                                       **
**  Website/Contact: https://www.polyphone.io                             **
**             Date: 01.01.2013                                           **
***************************************************************************/

#ifndef SERIALIZABLETYPES_H
#define SERIALIZABLETYPES_H

#include <cstdint>
#include <istream>
#include <ostream>
#include "modulatordata.h"

class quint32Reversed
{
public:
    quint32Reversed(uint32_t val = 0) : value(val) {}
    quint32Reversed &operator=(uint32_t val) { value = val; return *this; }
    uint32_t value;
};
std::istream &operator>>(std::istream &in, quint32Reversed &val);
std::ostream &operator<<(std::ostream &out, const quint32Reversed &val);

class quint16Reversed
{
public:
    quint16Reversed(uint16_t val = 0) : value(val) {}
    quint16Reversed &operator=(uint16_t val) { value = val; return *this; }
    uint16_t value;
};
std::istream &operator>>(std::istream &in, quint16Reversed &val);
std::ostream &operator<<(std::ostream &out, const quint16Reversed &val);

class qint16Reversed
{
public:
    qint16Reversed(int16_t val = 0) : value(val) {}
    qint16Reversed &operator=(int16_t val) { value = val; return *this; }
    int16_t value;
};
std::istream &operator>>(std::istream &in, qint16Reversed &val);
std::ostream &operator<<(std::ostream &out, const qint16Reversed &val);

std::istream &operator>>(std::istream &in, SFModulator &mod);
std::ostream &operator<<(std::ostream &out, const SFModulator &mod);

#endif // SERIALIZABLETYPES_H
