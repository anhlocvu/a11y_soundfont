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

#ifndef TREEMODEL_H
#define TREEMODEL_H

#include <functional>
#include <vector>
#include "basetypes.h"

class TreeItem;

class ITreeModelListener
{
public:
    virtual ~ITreeModelListener() = default;
    virtual void onElementBeingAdded(EltID /*id*/) {}
    virtual void onEndOfAddition() {}
    virtual void onElementUpdated(EltID /*id*/) {}
    virtual void onElementBeingDeleted(EltID /*id*/, bool /*storeExpandedState*/) {}
    virtual void onEndOfDeletion() {}
    virtual void onVisibilityChanged(EltID /*id*/) {}
};

class TreeModel
{
public:
    explicit TreeModel(TreeItem * rootItem);
    ~TreeModel();

    TreeItem * rootItem() const { return _rootItem; }

    void addListener(ITreeModelListener * listener);
    void removeListener(ITreeModelListener * listener);

    // Notifications called by TreeItem
    void elementBeingAdded(EltID id);
    void endOfAddition();
    void elementUpdated(EltID id);
    void elementBeingDeleted(EltID id, bool storeExpandedState);
    void endOfDeletion();
    void visibilityChanged(EltID id);

    // Clear linked root item cleanly before destruction
    void detachRoot() { _rootItem = nullptr; }

private:
    TreeItem * _rootItem;
    std::vector<ITreeModelListener *> _listeners;
};

#endif // TREEMODEL_H
