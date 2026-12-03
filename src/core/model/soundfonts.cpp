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

#include "soundfonts.h"
#include "soundfont.h"

Soundfonts::Soundfonts() :
    _soundfontCounter(0)
{

}

Soundfonts::~Soundfonts()
{
    for (auto &kv : _soundfonts)
        delete kv.second;
    _soundfonts.clear();
}

int Soundfonts::addSoundfont()
{
    _soundfonts[_soundfontCounter] = new Soundfont(EltID(elementSf2, _soundfontCounter, -1, -1, -1));
    return _soundfontCounter++;
}

Soundfont * Soundfonts::getSoundfont(int index)
{
    if ((_soundfonts.count(index) > 0))
        return _soundfonts[index];
    return nullptr;
}

ISynthSoundfont * Soundfonts::getSynthSoundfont(int index)
{
    return getSoundfont(index);
}

bool Soundfonts::deleteSoundfont(int index)
{
    auto it = _soundfonts.find(index);
    if (it != _soundfonts.end())
    {
        delete it->second;
        _soundfonts.erase(it);
        return true;
    }
    return false;
}

int Soundfonts::indexOf(Soundfont * soundfont)
{
    int pos = 0;
    for (const auto &kv : _soundfonts)
    {
        if (kv.second == soundfont)
            return pos;
        ++pos;
    }
    return -1;
}

TreeModel * Soundfonts::getModel(int indexSf2)
{
    if ((_soundfonts.count(indexSf2) > 0))
        return _soundfonts[indexSf2]->getModel();
    return nullptr;
}

std::vector<int> Soundfonts::getSoundfontIds() const
{
    std::vector<int> ids;
    ids.reserve(_soundfonts.size());
    for (const auto &kv : _soundfonts)
        ids.push_back(kv.first);
    return ids;
}
