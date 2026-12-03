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

#include "sf2pdtapart_inst.h"
#include <algorithm>
#include <ostream>

Sf2PdtaPart_inst::Sf2PdtaPart_inst() :
    _isValid(false),
    _iBagIndex(0)
{

}

std::ostream & operator << (std::ostream &out, Sf2PdtaPart_inst &inst)
{
    // Name
    std::string data = inst._name.substr(0, 20);
    if (!out.write(data.data(), static_cast<std::streamsize>(data.size())))
        return out;
    for (int i = 0; i < 20 - data.size(); i++)
        out.write("\0", static_cast<std::streamsize>(1));

    // Min index for pBag
    out << inst._iBagIndex;

    inst._isValid = true;
    return out;
}
