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

#include "sf2pdtapart.h"
#include "sf2sdtapart.h"
#include <ostream>
#include "sound.h"

Sf2PdtaPart::Sf2PdtaPart() :
    _isValid(false),
    _pdtaSize(0)
{

}

uint32_t Sf2PdtaPart::prepareBeforeWritingData(Sf2SdtaPart* sdtaPart, bool isSf3)
{
    // Constant strings
    memcpy(_LIST, "LIST", 4);
    memcpy(_pdta, "pdta", 4);
    memcpy(_phdr, "phdr", 4);
    memcpy(_pbag, "pbag", 4);
    memcpy(_pmod, "pmod", 4);
    memcpy(_pgen, "pgen", 4);
    memcpy(_inst, "inst", 4);
    memcpy(_ibag, "ibag", 4);
    memcpy(_imod, "imod", 4);
    memcpy(_igen, "igen", 4);
    memcpy(_shdr, "shdr", 4);

    // Sample properties
    uint32_t position = 0;
    for (int i = 0; i < sdtaPart->_sounds.size(); i++)
    {
        Sound* sound = sdtaPart->_sounds[i];
        char* rawData = nullptr;
        uint32_t rawDataLength = 0;
        if (isSf3)
            sound->getRawData(rawData, rawDataLength);

        _shdrs[i]._start.value = position;
        if (isSf3)
            _shdrs[i]._end.value = position + (rawDataLength > 0 ? rawDataLength : 2 * sound->getUInt32(champ_dwLength));
        else
            _shdrs[i]._end.value = position + sound->getUInt32(champ_dwLength);
        _shdrs[i]._startLoop.value = (isSf3 ? 0 : position) + sound->getUInt32(champ_dwStartLoop);
        _shdrs[i]._endLoop.value = (isSf3 ? 0 : position) + sound->getUInt32(champ_dwEndLoop);
        _shdrs[i]._sfSampleType.value |= (rawDataLength > 0 ? 0x10 : 0x00);

        // Go on
        position = _shdrs[i]._end.value;
        if (rawDataLength > 0)
        {
            // Possible padding
            if (rawDataLength % 4 != 0)
                position += 4 - (rawDataLength % 4);
        }
        else
        {
            // 46 zeros for non-compressed samples
            position += isSf3 ?  2 * 46 : 46;
        }
    }

    // Sizes
    _phdrSize.value = 38 * _phdrs.size();
    _pbagSize.value = 4 * _pbags.size();
    _pmodSize.value = 10 * _pmods.size();
    _pgenSize.value = 4 * _pgens.size();
    _instSize.value = 22 * _insts.size();
    _ibagSize.value = 4 * _ibags.size();
    _imodSize.value = 10 * _imods.size();
    _igenSize.value = 4 * _igens.size();
    _shdrSize.value = 46 * _shdrs.size();

    // Total size
    _pdtaSize = _phdrSize.value + _pbagSize.value + _pmodSize.value +
                _pgenSize.value + _instSize.value + _ibagSize.value +
                _imodSize.value +  _igenSize.value + _shdrSize.value +
                8 * 9 + 4;
    return 8 + _pdtaSize.value;
}

std::ostream & operator << (std::ostream &out, Sf2PdtaPart &pdta)
{
    // "LIST"
    if (!out.write(pdta._LIST, static_cast<std::streamsize>(4))) return out;

    // Size of the section "pdta"
    out << pdta._pdtaSize;

    // "pdta"
    if (!out.write(pdta._pdta, static_cast<std::streamsize>(4))) return out;

    /// Write PHDR

    // "phdr"
    if (!out.write(pdta._phdr, static_cast<std::streamsize>(4))) return out;

    // Size of the section "phdr"
    out << pdta._phdrSize;

    for (int i = 0; i < pdta._phdrs.size(); i++)
        out << pdta._phdrs[i];

    /// Write PBAG

    // "pbag"
    if (!out.write(pdta._pbag, static_cast<std::streamsize>(4))) return out;

    // Size of the section "pbag"
    out << pdta._pbagSize;

    for (int i = 0; i < pdta._pbags.size(); i++)
        out << pdta._pbags[i];

    /// Write PMOD

    // "pmod"
    if (!out.write(pdta._pmod, static_cast<std::streamsize>(4))) return out;

    // Size of the section "pmod"
    out << pdta._pmodSize;

    for (int i = 0; i < pdta._pmods.size(); i++)
        out << pdta._pmods[i];

    /// Write PGEN

    // "pgen"
    if (!out.write(pdta._pgen, static_cast<std::streamsize>(4))) return out;

    // Size of the section "pgen"
    out << pdta._pgenSize;

    for (int i = 0; i < pdta._pgens.size(); i++)
        out << pdta._pgens[i];

    /// Write INST

    // "inst"
    if (!out.write(pdta._inst, static_cast<std::streamsize>(4))) return out;

    // Size of the section "inst"
    out << pdta._instSize;

    for (int i = 0; i < pdta._insts.size(); i++)
        out << pdta._insts[i];

    /// Write IBAG

    // "ibag"
    if (!out.write(pdta._ibag, static_cast<std::streamsize>(4))) return out;

    // Size of the section "ibag"
    out << pdta._ibagSize;

    for (int i = 0; i < pdta._ibags.size(); i++)
        out << pdta._ibags[i];

    /// Write IMOD

    // "imod"
    if (!out.write(pdta._imod, static_cast<std::streamsize>(4))) return out;

    // Size of the section "imod"
    out << pdta._imodSize;

    for (int i = 0; i < pdta._imods.size(); i++)
        out << pdta._imods[i];

    /// Write IGEN

    // "igen"
    if (!out.write(pdta._igen, static_cast<std::streamsize>(4))) return out;

    // Size of the section "igen"
    out << pdta._igenSize;

    for (int i = 0; i < pdta._igens.size(); i++)
        out << pdta._igens[i];

    /// Write SHDR

    // "shdr"
    if (!out.write(pdta._shdr, static_cast<std::streamsize>(4))) return out;

    // Size of the section "shdr"
    out << pdta._shdrSize;

    for (int i = 0; i < pdta._shdrs.size(); i++)
        out << pdta._shdrs[i];

    pdta._isValid = true;
    return out;
}
