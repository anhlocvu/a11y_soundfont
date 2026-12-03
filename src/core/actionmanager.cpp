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

#include "actionmanager.h"
#include "actionset.h"
#include "action.h"

ActionManager::~ActionManager()
{
    clearCurrentActionSet();
    for (auto &kv : _actionSets)
        delete kv.second;
    _actionSets.clear();
}

void ActionManager::setDropIdCallback(std::function<void(EltID)> cb)
{
    _onDropId = std::move(cb);
    for (auto &kv : _actionSets)
        kv.second->setDropIdCallback(_onDropId);
}

void ActionManager::add(Action *action)
{
    _currentActions.insert(_currentActions.begin(), action);
}

std::vector<int> ActionManager::commitActionSet()
{
    if (_currentActions.empty())
        return {};

    std::map<int, std::vector<Action *>> actionsPerSoundfont;
    for (Action *action : _currentActions)
        actionsPerSoundfont[action->id.indexSf2].push_back(action);
    _currentActions.clear();

    std::vector<int> modifiedSf2;
    modifiedSf2.reserve(actionsPerSoundfont.size());
    for (auto &kv : actionsPerSoundfont)
    {
        const int sf2Index = kv.first;
        modifiedSf2.push_back(sf2Index);
        if (_actionSets.find(sf2Index) == _actionSets.end())
        {
            auto *set = new ActionSet();
            if (_onDropId)
                set->setDropIdCallback(_onDropId);
            _actionSets[sf2Index] = set;
        }
        _actionSets[sf2Index]->addActions(std::move(kv.second));
    }

    return modifiedSf2;
}

void ActionManager::clearCurrentActionSet()
{
    for (Action *a : _currentActions)
        delete a;
    _currentActions.clear();
}

int ActionManager::getEdition(int sf2Index) const
{
    auto it = _actionSets.find(sf2Index);
    return it != _actionSets.end() ? it->second->getCurrentEdition() : 0;
}

bool ActionManager::isUndoable(int sf2Index) const
{
    auto it = _actionSets.find(sf2Index);
    return it != _actionSets.end() ? it->second->isUndoable() : false;
}

bool ActionManager::isRedoable(int sf2Index) const
{
    auto it = _actionSets.find(sf2Index);
    return it != _actionSets.end() ? it->second->isRedoable() : false;
}

std::vector<Action *> ActionManager::undo(int sf2Index)
{
    commitActionSet();
    auto it = _actionSets.find(sf2Index);
    return it != _actionSets.end() ? it->second->undo() : std::vector<Action *>{};
}

std::vector<Action *> ActionManager::redo(int sf2Index)
{
    commitActionSet();
    auto it = _actionSets.find(sf2Index);
    return it != _actionSets.end() ? it->second->redo() : std::vector<Action *>{};
}

void ActionManager::dropSoundfont(int sf2Index)
{
    auto it = _actionSets.find(sf2Index);
    if (it != _actionSets.end())
    {
        delete it->second;
        _actionSets.erase(it);
    }
}
