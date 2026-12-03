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

#include "serializabletypes.h"

std::istream &operator>>(std::istream &in, quint32Reversed &val)
{
    uint8_t b[4] = {};
    in.read(reinterpret_cast<char *>(b), 4);
    val.value = (static_cast<uint32_t>(b[3]) << 24) |
                (static_cast<uint32_t>(b[2]) << 16) |
                (static_cast<uint32_t>(b[1]) << 8) |
                static_cast<uint32_t>(b[0]);
    return in;
}

std::ostream &operator<<(std::ostream &out, const quint32Reversed &val)
{
    const uint8_t b[4] = {
        static_cast<uint8_t>(val.value & 0xFF),
        static_cast<uint8_t>((val.value >> 8) & 0xFF),
        static_cast<uint8_t>((val.value >> 16) & 0xFF),
        static_cast<uint8_t>((val.value >> 24) & 0xFF)
    };
    out.write(reinterpret_cast<const char *>(b), 4);
    return out;
}

std::istream &operator>>(std::istream &in, quint16Reversed &val)
{
    uint8_t b[2] = {};
    in.read(reinterpret_cast<char *>(b), 2);
    val.value = static_cast<uint16_t>((static_cast<uint16_t>(b[1]) << 8) | b[0]);
    return in;
}

std::ostream &operator<<(std::ostream &out, const quint16Reversed &val)
{
    const uint8_t b[2] = {
        static_cast<uint8_t>(val.value & 0xFF),
        static_cast<uint8_t>((val.value >> 8) & 0xFF)
    };
    out.write(reinterpret_cast<const char *>(b), 2);
    return out;
}

std::istream &operator>>(std::istream &in, qint16Reversed &val)
{
    uint8_t b[2] = {};
    in.read(reinterpret_cast<char *>(b), 2);
    val.value = static_cast<int16_t>((static_cast<uint16_t>(b[1]) << 8) | b[0]);
    return in;
}

std::ostream &operator<<(std::ostream &out, const qint16Reversed &val)
{
    const uint16_t u = static_cast<uint16_t>(val.value);
    const uint8_t b[2] = {
        static_cast<uint8_t>(u & 0xFF),
        static_cast<uint8_t>((u >> 8) & 0xFF)
    };
    out.write(reinterpret_cast<const char *>(b), 2);
    return out;
}

std::istream &operator>>(std::istream &in, SFModulator &mod)
{
    uint8_t b[2] = {};
    in.read(reinterpret_cast<char *>(b), 2);
    mod.Type = static_cast<ModType>(b[1] >> 2);
    mod.isBipolar = ((b[1] >> 1) & 0x01) > 0;
    mod.isDescending = (b[1] & 0x01) > 0;
    mod.CC = (b[0] >> 7) > 0;
    mod.Index = (b[0] & 0x7F);
    return in;
}

std::ostream &operator<<(std::ostream &out, const SFModulator &mod)
{
    const uint8_t b[2] = {
        static_cast<uint8_t>(((mod.CC ? 1 : 0) << 7) + mod.Index),
        static_cast<uint8_t>((mod.Type << 2) + ((mod.isBipolar ? 1 : 0) << 1) + (mod.isDescending ? 1 : 0))
    };
    out.write(reinterpret_cast<const char *>(b), 2);
    return out;
}
