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

#include "idlist.h"
#include <algorithm>

namespace
{
bool containsInt(const std::vector<int> &vec, int value)
{
    return std::find(vec.begin(), vec.end(), value) != vec.end();
}
} // namespace

void IdList::resetComputedLists()
{
    _computedLists.clear();
}

IdList IdList::getSelectedIds(ElementType type)
{
    auto cached = _computedLists.find(type);
    if (cached != _computedLists.end())
        return cached->second;

    IdList result;
    switch (type)
    {
    case elementSf2:
    {
        std::vector<int> sf2s;
        for (const EltID &id : *this)
        {
            if (id.indexSf2 != -1 && !containsInt(sf2s, id.indexSf2))
            {
                sf2s.push_back(id.indexSf2);
                result.push_back(EltID(elementSf2, id.indexSf2, -1, -1, -1));
            }
        }
        break;
    }
    case elementSmpl:
    {
        std::map<int, std::vector<int>> seen;
        for (const EltID &id : *this)
        {
            if (id.indexSf2 != -1 && id.typeElement == elementSmpl && id.indexElt != -1 &&
                !containsInt(seen[id.indexSf2], id.indexElt))
            {
                seen[id.indexSf2].push_back(id.indexElt);
                result.push_back(EltID(elementSmpl, id.indexSf2, id.indexElt, -1, -1));
            }
        }
        break;
    }
    case elementInst:
    {
        std::map<int, std::vector<int>> seen;
        for (const EltID &id : *this)
        {
            if (id.indexSf2 != -1 &&
                (id.typeElement == elementInst || id.typeElement == elementInstSmpl) &&
                id.indexElt != -1 &&
                !containsInt(seen[id.indexSf2], id.indexElt))
            {
                seen[id.indexSf2].push_back(id.indexElt);
                result.push_back(EltID(elementInst, id.indexSf2, id.indexElt, -1, -1));
            }
        }
        break;
    }
    case elementPrst:
    {
        std::map<int, std::vector<int>> seen;
        for (const EltID &id : *this)
        {
            if (id.indexSf2 != -1 &&
                (id.typeElement == elementPrst || id.typeElement == elementPrstInst) &&
                id.indexElt != -1 &&
                !containsInt(seen[id.indexSf2], id.indexElt))
            {
                seen[id.indexSf2].push_back(id.indexElt);
                result.push_back(EltID(elementPrst, id.indexSf2, id.indexElt, -1, -1));
            }
        }
        break;
    }
    case elementInstSmpl:
    case elementPrstInst:
    {
        std::map<int, std::map<int, std::vector<int>>> seen;
        for (const EltID &id : *this)
        {
            if (id.indexSf2 != -1 && id.typeElement == type && id.indexElt != -1 && id.indexElt2 != -1 &&
                !containsInt(seen[id.indexSf2][id.indexElt], id.indexElt2))
            {
                seen[id.indexSf2][id.indexElt].push_back(id.indexElt2);
                result.push_back(EltID(type, id.indexSf2, id.indexElt, id.indexElt2, -1));
            }
        }
        break;
    }
    default:
        break;
    }

    _computedLists[type] = result;
    return result;
}

EltID IdList::getFirstId(ElementType type)
{
    IdList ids = getSelectedIds(type);
    if (ids.empty())
        return EltID();
    return ids.front();
}

bool IdList::isElementUnique(ElementType type)
{
    return getSelectedIds(type).size() == 1;
}

bool IdList::areAllWithType(ElementType type) const
{
    if (empty())
        return false;

    for (const EltID &id : *this)
    {
        switch (type)
        {
        case elementSmpl:
            if (id.typeElement != elementSmpl)
                return false;
            break;
        case elementInst:
            if (id.typeElement != elementInst && id.typeElement != elementInstSmpl)
                return false;
            break;
        case elementPrst:
            if (id.typeElement != elementPrst && id.typeElement != elementPrstInst)
                return false;
            break;
        case elementSf2:
            if (id.typeElement != elementSf2)
                return false;
            break;
        default:
            return false;
        }
    }
    return true;
}

bool IdList::sameType() const
{
    if (empty())
        return true;
    const ElementType first = front().typeElement;
    for (size_t i = 1; i < size(); ++i)
    {
        if ((*this)[i].typeElement != first)
            return false;
    }
    return true;
}
