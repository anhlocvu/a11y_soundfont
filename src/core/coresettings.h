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

#ifndef CORESETTINGS_H
#define CORESETTINGS_H

#include <functional>
#include <string>

/// Application preferences read by core without depending on UI settings.
class CoreSettings
{
public:
    /// All samples loaded in memory when a soundfont is opened (player mode)
    static bool loadAllSamples;

    /// Type of the default modulator "velocity => filter cutoff", used by sfz import
    static std::function<int()> modulatorVelToFilterType;

    /// MIDI key number from its name in an sfz file (C4 = 60, -1 if invalid)
    static std::function<int(const std::string &keyName)> sfzKeyNumber;
};

#endif // CORESETTINGS_H
