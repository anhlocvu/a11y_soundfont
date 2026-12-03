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

#include "sf2sdtapart.h"
#include <ostream>
#include "sound.h"
#include "sampleutils.h"

const uint32_t Sf2SdtaPart::BLOCK_SIZE = 1024;

Sf2SdtaPart::Sf2SdtaPart() :
    _isValid(false),
    _sdtaSize(0),
    _smplSize(0),
    _sm24Size(0),
    _sample24bits(false)
{

}

uint32_t Sf2SdtaPart::prepareBeforeWritingData(bool isSf3, double qualityValue)
{
    _isSf3 = isSf3;

    // Constant strings
    memcpy(_LIST, "LIST", 4);
    memcpy(_sdta, "sdta", 4);

    // Sizes
    _smplSize.value = 0;
    _sm24Size.value = 0;
    for (Sound * sound : _sounds)
    {
        if (_isSf3 && (qualityValue > 0 || sound->isRawDataUnchanged()))
        {
            if (!sound->isRawDataUnchanged())
            {
                // Compress data for knowing the size
                if (!compressSample(sound, qualityValue))
                    return 0;
            }

            // Read the compress size
            char * rawData;
            uint32_t rawDataLength;
            sound->getRawData(rawData, rawDataLength);
            _smplSize.value += rawDataLength;

            // Possible padding
            if (rawDataLength % 4 != 0)
            {
                int padNumber = 4 - (rawDataLength % 4);
                _smplSize.value += padNumber;
            }
        }
        else
            _smplSize.value += 2 * (sound->getUInt32(champ_dwLength) + 46); // Extra '0' required by the format
    }
    _sdtaSize.value = _smplSize.value + 12;

    if (_sample24bits && !isSf3)
    {
        _sm24Size.value = _smplSize.value / 2;
        _sm24Size.value += (_sm24Size.value % 2); // Even size
        _sdtaSize.value += _sm24Size.value + 8;
    }

    return 8 + _sdtaSize.value;
}

std::ostream & operator << (std::ostream &out, Sf2SdtaPart &sdta)
{
    // "LIST"
    if (!out.write(sdta._LIST, static_cast<std::streamsize>(4))) return out;

    // Size of the section "pdta"
    out << sdta._sdtaSize;

    // "sdta"
    if (!out.write(sdta._sdta, static_cast<std::streamsize>(4))) return out;

    // "smpl" with its size
    if (!out.write("smpl", static_cast<std::streamsize>(4))) return out;
    out << sdta._smplSize;

    // 16-bit part
    uint32_t sampleLength;
    int16_t * data16;
    uint8_t * data24;
    AttributeValue val;
    val.dwValue = sdta._position + 5 * 4;
    for (Sound * sound : sdta._sounds)
    {
        // Raw data is preferred if available (compressed sf3 data)
        char * rawData = nullptr;
        uint32_t rawDataLength = 0;
        sound->getRawData(rawData, rawDataLength);
        if (sdta._isSf3 && rawDataLength > 0)
        {
            if (!out.write(rawData, static_cast<std::streamsize>(rawDataLength)))
                return out;
            sound->set(champ_dwStart16, val);
            val.dwValue += rawDataLength;

            // Possible padding
            if (rawDataLength % 4 != 0)
            {
                int padNumber = 4 - (rawDataLength % 4);
                for (int i = 0; i < padNumber; i++)
                    out.write("\0", static_cast<std::streamsize>(1));
                val.dwValue += padNumber;
            }
        }
        else
        {
            sound->getData(sampleLength, data16, data24, false, false);
            sampleLength *= sizeof(int16_t);
            if (!out.write(reinterpret_cast<const char*>(data16), static_cast<std::streamsize>(sampleLength)))
                return out;
            sound->set(champ_dwStart16, val);

            // Extra 46 values
            for (int i = 0; i < 46; i++)
                out.write("\0\0", static_cast<std::streamsize>(2));

            val.dwValue += sampleLength + 46 * 2;
        }
    }

    // Possible extra 8-bit part
    if (sdta._sample24bits && !sdta._isSf3)
    {
        // "sm24" with its size
        if (!out.write("sm24", static_cast<std::streamsize>(4))) return out;
        out << sdta._sm24Size;

        val.dwValue += 2 * 4;
        for (Sound * sound : sdta._sounds)
        {
            sound->getData(sampleLength, data16, data24, false, false);
            if (!out.write(reinterpret_cast<const char*>(data24), static_cast<std::streamsize>(sampleLength)))
                return out;
            sound->set(champ_dwStart24, val);

            // Extra 46 values
            for (int i = 0; i < 46; i++)
                out.write("\0", static_cast<std::streamsize>(1));

            val.dwValue += sampleLength + 46;
        }

        // Possible ending 0 (for an even number of bytes)
        if (val.dwValue % 2)
            out.write("\0", static_cast<std::streamsize>(1));
    }

    sdta._isValid = true;
    return out;
}

bool Sf2SdtaPart::compressSample(Sound* sound, double quality)
{
    // 16-bit data
    uint32_t sampleLength;
    int16_t* data16;
    uint8_t* data24;
    sound->getData(sampleLength, data16, data24, false, false);

    std::vector<uint8_t> compressedData = SampleUtils::compressSample(data16, sampleLength, sound->getUInt32(champ_dwSampleRate), quality);
    if (compressedData.empty())
        return false;

    sound->setRawData(reinterpret_cast<const char*>(compressedData.data()), static_cast<uint32_t>(compressedData.size()));
    return true;
}
