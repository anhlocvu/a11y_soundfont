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

#ifndef IDLIST_H
#define IDLIST_H

#include <algorithm>
#include <map>
#include <vector>
#include "eltid.h"

class IdList : public std::vector<EltID>
{
public:
    IdList() = default;
    explicit IdList(const EltID &id) { push_back(id); }

    /// Clear cached computed projections if items were modified directly
    void resetComputedLists();

    /// Get all distinct IDs of a specific type derived from the current selection
    IdList getSelectedIds(ElementType type);

    /// Get the first ID of a specific type, or unknown EltID if none
    EltID getFirstId(ElementType type);

    /// True if selection resolves to exactly one element of the given type
    bool isElementUnique(ElementType type);

    /// True if non-empty and all elements belong to the given type (including child zones for inst/prst)
    bool areAllWithType(ElementType type) const;

    /// True if empty or all elements share the same ElementType
    bool sameType() const;

    /// True if the exact ID is in the list
    bool contains(const EltID &id) const
    {
        return std::find(begin(), end(), id) != end();
    }

private:
    std::map<ElementType, IdList> _computedLists;
};

#endif // IDLIST_H
