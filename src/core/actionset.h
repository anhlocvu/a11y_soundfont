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

#ifndef ACTIONSET_H
#define ACTIONSET_H

#include <functional>
#include <utility>
#include <vector>
#include "basetypes.h"

class Action;

class ActionSet
{
public:
    ActionSet() = default;
    ~ActionSet();

    void setDropIdCallback(std::function<void(EltID)> cb) { _onDropId = std::move(cb); }

    /// Add a new set of actions as a new undo step
    void addActions(std::vector<Action *> actions);

    /// Current edition corresponding to the latest undo
    int getCurrentEdition() const;

    bool isUndoable() const;
    bool isRedoable() const;

    /// Perform an undo/redo and return the actions to apply
    std::vector<Action *> undo();
    std::vector<Action *> redo();

private:
    void clearRedo();
    void cleanUndo();

    static const int UNDO_NUMBER;

    std::vector<std::pair<int, std::vector<Action *>>> _redoActions;
    std::vector<std::pair<int, std::vector<Action *>>> _undoActions;
    int _latestEdition = 0;
    std::function<void(EltID)> _onDropId;
};

#endif // ACTIONSET_H
