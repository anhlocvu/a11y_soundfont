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

#include "actionset.h"
#include "action.h"

const int ActionSet::UNDO_NUMBER = 50;

namespace
{
void deleteActions(std::vector<Action *> &actions)
{
    for (Action *a : actions)
        delete a;
    actions.clear();
}
} // namespace

ActionSet::~ActionSet()
{
    for (auto &item : _redoActions)
        deleteActions(item.second);
    for (auto &item : _undoActions)
        deleteActions(item.second);
}

void ActionSet::addActions(std::vector<Action *> actions)
{
    if (actions.empty())
        return;

    clearRedo();
    ++_latestEdition;
    _undoActions.insert(_undoActions.begin(), std::make_pair(_latestEdition, std::move(actions)));
    cleanUndo();
}

int ActionSet::getCurrentEdition() const
{
    if (_undoActions.empty())
        return 0;
    return _undoActions.front().first;
}

bool ActionSet::isUndoable() const
{
    return !_undoActions.empty();
}

bool ActionSet::isRedoable() const
{
    return !_redoActions.empty();
}

std::vector<Action *> ActionSet::undo()
{
    if (_undoActions.empty())
        return {};

    _redoActions.insert(_redoActions.begin(), std::move(_undoActions.front()));
    _undoActions.erase(_undoActions.begin());
    return _redoActions.front().second;
}

std::vector<Action *> ActionSet::redo()
{
    if (_redoActions.empty())
        return {};

    _undoActions.insert(_undoActions.begin(), std::move(_redoActions.front()));
    _redoActions.erase(_redoActions.begin());
    return _undoActions.front().second;
}

void ActionSet::clearRedo()
{
    while (!_redoActions.empty())
    {
        auto item = std::move(_redoActions.back());
        _redoActions.pop_back();
        for (Action *actionToDelete : item.second)
        {
            if (actionToDelete->typeAction == Action::TypeCreation && _onDropId)
                _onDropId(actionToDelete->id);
            delete actionToDelete;
        }
    }
}

void ActionSet::cleanUndo()
{
    while (static_cast<int>(_undoActions.size()) > UNDO_NUMBER)
    {
        auto item = std::move(_undoActions.back());
        _undoActions.pop_back();
        for (size_t i = item.second.size(); i > 0; --i)
        {
            Action *actionToDelete = item.second[i - 1];
            if (actionToDelete->typeAction == Action::TypeRemoval && _onDropId)
                _onDropId(actionToDelete->id);
            delete actionToDelete;
        }
    }
}
