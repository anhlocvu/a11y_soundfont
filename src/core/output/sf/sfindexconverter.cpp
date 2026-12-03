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

#include "sfindexconverter.h"
#include <algorithm>
#include "soundfontmanager.h"

SfIndexConverter::SfIndexConverter(EltID id)
{
    _indexes = SoundfontManager::getInstance()->getSiblings(id);
}

int SfIndexConverter::getIndexOf(int index, bool isModDestOper)
{
    int correspondingIndex = 0;

    if (isModDestOper)
    {
        if (index < 32768) // Same destination
            correspondingIndex = index;
        else
        {
            auto it = std::find(_indexes.begin(), _indexes.end(), index - 32768);
            if (it != _indexes.end()) // Adapt the destination mod
                correspondingIndex = 32768 + static_cast<int>(std::distance(_indexes.begin(), it));
        }
    }
    else
    {
        auto it = std::find(_indexes.begin(), _indexes.end(), index);
        if (it != _indexes.end())
            correspondingIndex = static_cast<int>(std::distance(_indexes.begin(), it));
    }

    return correspondingIndex;
}
