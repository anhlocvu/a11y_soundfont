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

#ifndef SAMPLEWRITERWAV_H
#define SAMPLEWRITERWAV_H

#include <string>
#include <vector>
#include "basetypes.h"
#include "sound.h"

class SampleWriterWav
{
public:
    explicit SampleWriterWav(std::string fileName);

    void write(Sound * sound);
    void write(Sound * leftSound, Sound * rightSound);

private:
    static std::vector<uint8_t> convertTo16bit(int16_t * data16, uint32_t length);
    static std::vector<uint8_t> convertTo24bit(int16_t * data16, uint8_t * data24, uint32_t length);
    static std::vector<uint8_t> from2MonoTo1Stereo(std::vector<uint8_t> baData1, std::vector<uint8_t> baData2, uint16_t wBps);

    std::string _fileName;
};

#endif // SAMPLEWRITERWAV_H
