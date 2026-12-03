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

#ifndef INDEXEDELEMENTLIST_H
#define INDEXEDELEMENTLIST_H

#include <algorithm>
#include <vector>

template <class T>
class IndexedElementList
{
public:
    /// Add an element and return its stable index
    int add(T elt)
    {
        _elementsByIndex.push_back(elt);
        _elementsByPosition.push_back(elt);
        return static_cast<int>(_elementsByIndex.size()) - 1;
    }

    /// Take an element at a specific index, marking the index slot null
    T takeAtIndex(int index)
    {
        T elt = _elementsByIndex[static_cast<size_t>(index)];
        _elementsByIndex[static_cast<size_t>(index)] = nullptr;
        auto it = std::find(_elementsByPosition.begin(), _elementsByPosition.end(), elt);
        if (it != _elementsByPosition.end())
            _elementsByPosition.erase(it);
        return elt;
    }

    T atIndex(int index) const
    {
        return _elementsByIndex[static_cast<size_t>(index)];
    }

    T atPosition(int position) const
    {
        return _elementsByPosition[static_cast<size_t>(position)];
    }

    int positionCount() const
    {
        return static_cast<int>(_elementsByPosition.size());
    }

    int indexCount() const
    {
        return static_cast<int>(_elementsByIndex.size());
    }

    const std::vector<T> &values() const { return _elementsByPosition; }

    int positionOfIndex(int index) const
    {
        if (index < 0 || index >= static_cast<int>(_elementsByIndex.size()))
            return -1;
        T elt = _elementsByIndex[static_cast<size_t>(index)];
        auto it = std::find(_elementsByPosition.begin(), _elementsByPosition.end(), elt);
        if (it == _elementsByPosition.end())
            return -1;
        return static_cast<int>(std::distance(_elementsByPosition.begin(), it));
    }

private:
    std::vector<T> _elementsByIndex;
    std::vector<T> _elementsByPosition;
};

#endif // INDEXEDELEMENTLIST_H
