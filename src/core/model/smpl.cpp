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

#include "smpl.h"
#include "utils.h"

Smpl::Smpl(int row, TreeItem *parent, EltID id) : TreeItem(id, parent),
    _wSampleLink(0), // A mono sample may never receive a link (import of a DLS file)
    _sfSampleType(monoSample),
    _row(row)
{

}

int Smpl::childCount() const
{
    return 0;
}

TreeItem * Smpl::child(int row)
{
    (void)row;
    return nullptr;
}

std::string Smpl::display()
{
    return _name.empty() ? "..." : _name;
}

std::string Smpl::sortText()
{
    return _nameSort;
}

void Smpl::setName(std::string name)
{
    _name = name;
    _nameSort = Utils::toLowerAscii(Utils::removeAccents(_name));
    notifyUpdate();
}

int Smpl::indexOfId(int id)
{
    (void)id;
    return -1;
}
