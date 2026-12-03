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

#include "grandorgueranklink.h"
#include "grandorguedatathrough.h"

GrandOrgueRankLink::GrandOrgueRankLink() :
    _rankId(-1),
    _firstKey(36)
{
}

void GrandOrgueRankLink::readData(const std::string &key, const std::string &value)
{
    if (key == "#")
    {
        if (!GrandOrgueDataThrough::parseInt(value, _rankId))
            _rankId = -1;
    }
    else
        _properties[key] = value;
}

void GrandOrgueRankLink::preProcess(int firstKey)
{
    _firstKey = firstKey;
}

RangesType GrandOrgueRankLink::getKeyRange()
{
    RangesType keyRange;
    keyRange.byLo = 0;
    keyRange.byHi = 127;

    auto itFirst = _properties.find("firstaccessiblekeynumber");
    auto itCount = _properties.find("pipecount");
    if (itFirst != _properties.end() && itCount != _properties.end())
    {
        int val1 = 0, val2 = 0;
        if (!GrandOrgueDataThrough::parseInt(itFirst->second, val1) ||
            !GrandOrgueDataThrough::parseInt(itCount->second, val2))
            return keyRange;
        val1 += _firstKey - 1;
        val2 += val1 - 1;
        if (val1 >= 0 && val2 >= 0 && val1 < 128 && val2 < 128)
        {
            keyRange.byLo = static_cast<uint8_t>(val1);
            keyRange.byHi = static_cast<uint8_t>(val2);
        }
    }

    return keyRange;
}

int GrandOrgueRankLink::getFirstPipeIndex()
{
    int result = 1;
    auto it = _properties.find("firstpipenumber");
    if (it != _properties.end())
    {
        int parsed = 1;
        if (GrandOrgueDataThrough::parseInt(it->second, parsed))
            result = parsed;
    }
    return result;
}
