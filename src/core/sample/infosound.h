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

#ifndef INFOSOUND_H
#define INFOSOUND_H

#include <cstdint>
#include <utility>
#include <vector>

class InfoSound
{
public:
    InfoSound()
    {
        reset();
    }

    void reset()
    {
        dwStart = 0;
        dwStart2 = 0;
        dwLength = 0;
        dwSampleRate = 0;
        wChannels = 0;
        wBpsFile = 0;
        loops.clear();
        dwRootKey = 60; // Middle C
        wChannel = 0;
        iFineTune = 0;
        pitchDefined = false;
        rawDataAvailable = false;
    }

    uint32_t dwStart;
    uint32_t dwStart2; // for sf2: 24-bit data stored in 2 blocks
    uint32_t dwLength;
    uint32_t dwSampleRate;
    uint16_t wChannels;
    uint16_t wBpsFile; // bits per sample (16 / 24)
    std::vector<std::pair<uint32_t, uint32_t>> loops;
    uint32_t dwRootKey;
    uint16_t wChannel;
    int16_t iFineTune; // from -100 to 100 cents
    bool pitchDefined;
    bool rawDataAvailable;
};

#endif // INFOSOUND_H
