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

#include "sf2header.h"
#include <cstring>
#include <ostream>
#include "sf2pdtapart.h"
#include "sf2sdtapart.h"

Sf2Header::Sf2Header() :
    _isValid(false),
    _size(0),
    _infoSize(0),
    _hasDefaultModulators(false)
{

}

void Sf2Header::prepareBeforeWritingData(Sf2SdtaPart * sdtaPart, Sf2PdtaPart * pdtaPart, bool isSf3, double qualityValue)
{
    // Constant strings
    memcpy(_RIFF, "RIFF", 4);
    memcpy(_sfbk, "sfbk", 4);
    memcpy(_LIST, "LIST", 4);
    memcpy(_INFO, "INFO", 4);

    // Sizes
    _infoSize.value = 4;
    for (const auto &kv : _infos)
    {
        const std::string &data = kv.second;
        _infoSize.value += static_cast<uint32_t>(8 + data.size() + 1); // Extra zero
        _infoSize.value += _infoSize.value % 2; // Even size: another zero
    }
    _infoSize.value += static_cast<uint32_t>(12 * _versions.size());
    if (_hasDefaultModulators)
        _infoSize.value += 8 + _defaultModulators.size();

    _size = 12 + _infoSize.value +
            sdtaPart->prepareBeforeWritingData(isSf3, qualityValue) +
            pdtaPart->prepareBeforeWritingData(sdtaPart, isSf3);
    sdtaPart->_position = 20 + _infoSize.value;
}

std::ostream & operator << (std::ostream &out, Sf2Header &header)
{
    // RIFF
    if (!out.write(header._RIFF, static_cast<std::streamsize>(4))) return out;

    // Full size - 8
    out << header._size;

    // "sfbk"
    if (!out.write(header._sfbk, static_cast<std::streamsize>(4))) return out;

    // "LIST"
    if (!out.write(header._LIST, static_cast<std::streamsize>(4))) return out;

    // Size of the section "INFO"
    out << header._infoSize;

    // "INFO"
    if (!out.write(header._INFO, static_cast<std::streamsize>(4))) return out;

    quint16Reversed val16Tmp;
    quint32Reversed val32Tmp;
    for (const auto &kv : header._versions)
    {
        out.write(kv.first.c_str(), static_cast<std::streamsize>(4));
        val32Tmp.value = 4;
        out << val32Tmp;
        val16Tmp.value = kv.second.wMajor;
        out << val16Tmp;
        val16Tmp.value = kv.second.wMinor;
        out << val16Tmp;
    }
    for (const auto &kv : header._infos)
    {
        const std::string &data = kv.second;

        out.write(kv.first.c_str(), static_cast<std::streamsize>(4));
        val32Tmp.value = data.size() + 1;
        if (val32Tmp.value % 2 == 1)
        {
            val32Tmp.value += 1;
            out << val32Tmp;
            if (!out.write(data.data(), static_cast<std::streamsize>(data.size())))
                return out;
            out.write("\0\0", static_cast<std::streamsize>(2));
        }
        else
        {
            out << val32Tmp;
            if (!out.write(data.data(), static_cast<std::streamsize>(data.size())))
                return out;
            out.write("\0", static_cast<std::streamsize>(1));
        }
    }

    // Default modulators of the soundfont, after the texts
    if (header._hasDefaultModulators)
    {
        out.write("DMOD", static_cast<std::streamsize>(4));
        val32Tmp.value = header._defaultModulators.size();
        out << val32Tmp;
        if (!out.write(header._defaultModulators.data(), static_cast<std::streamsize>(header._defaultModulators.size())))
            return out;
    }

    header._isValid = true;
    return out;
}
