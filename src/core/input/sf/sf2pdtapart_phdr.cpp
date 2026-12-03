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

#include "sf2pdtapart_phdr.h"
#include <algorithm>
#include <ostream>

Sf2PdtaPart_phdr::Sf2PdtaPart_phdr() :
    _isValid(false),
    _preset(0),
    _bank(0),
    _pBagIndex(0),
    _library(0),
    _genre(0),
    _morphology(0)
{

}

std::ostream & operator << (std::ostream &out, Sf2PdtaPart_phdr &phdr)
{
    // Name
    std::string data = phdr._name.substr(0, 20);
    if (!out.write(data.data(), static_cast<std::streamsize>(data.size())))
        return out;
    for (int i = 0; i < 20 - data.size(); i++)
        out.write("\0", static_cast<std::streamsize>(1));

    // Preset, bank
    out << phdr._preset << phdr._bank;

    // Min index for pBag
    out << phdr._pBagIndex;

    // Characteristics
    out << phdr._library << phdr._genre << phdr._morphology;

    phdr._isValid = true;
    return out;
}
