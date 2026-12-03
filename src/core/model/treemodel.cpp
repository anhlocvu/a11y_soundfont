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

#include "treemodel.h"
#include <algorithm>
#include "treeitem.h"

TreeModel::TreeModel(TreeItem * rootItem) :
    _rootItem(rootItem)
{
}

TreeModel::~TreeModel() = default;

void TreeModel::addListener(ITreeModelListener * listener)
{
    if (listener != nullptr && std::find(_listeners.begin(), _listeners.end(), listener) == _listeners.end())
        _listeners.push_back(listener);
}

void TreeModel::removeListener(ITreeModelListener * listener)
{
    auto it = std::find(_listeners.begin(), _listeners.end(), listener);
    if (it != _listeners.end())
        _listeners.erase(it);
}

void TreeModel::elementBeingAdded(EltID id)
{
    for (ITreeModelListener * listener : _listeners)
        listener->onElementBeingAdded(id);
}

void TreeModel::endOfAddition()
{
    for (ITreeModelListener * listener : _listeners)
        listener->onEndOfAddition();
}

void TreeModel::elementUpdated(EltID id)
{
    for (ITreeModelListener * listener : _listeners)
        listener->onElementUpdated(id);
}

void TreeModel::elementBeingDeleted(EltID id, bool storeExpandedState)
{
    for (ITreeModelListener * listener : _listeners)
        listener->onElementBeingDeleted(id, storeExpandedState);
}

void TreeModel::endOfDeletion()
{
    for (ITreeModelListener * listener : _listeners)
        listener->onEndOfDeletion();
}

void TreeModel::visibilityChanged(EltID id)
{
    for (ITreeModelListener * listener : _listeners)
        listener->onVisibilityChanged(id);
}
