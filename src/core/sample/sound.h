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

#ifndef SOUND_H
#define SOUND_H

#include <string>
#include <vector>
#include "basetypes.h"
#include "infosound.h"

class SampleReader;

class Sound
{
public:
    Sound();
    ~Sound();

    // Get information about the sample loaded
    const std::string &getError() const { return _error; }
    const std::string &getFileName() const { return _fileName; }
    void getData(uint32_t &sampleLength, int16_t* &data16, uint8_t* &data24, bool forceReload, bool getCopy);
    std::vector<float> getDataFloat(bool forceReload);
    float getPeak(); // Largest absolute value of the data, 1 being the full scale
    std::string getDataHash(); // Hash of the raw data if unchanged (no decompression), otherwise of the data (empty if no data)
    uint32_t getUInt32(AttributeType champ); // For everything but the pitch correction
    int32_t getInt32(AttributeType champ); // For the pitch correction

    // Set data
    void set(AttributeType champ, AttributeValue value);
    bool setFileName(const std::string &fileName, bool tryFindRootKey = true);
    void setDataFloat(const std::vector<float> &data);
    void loadSample(bool forceReload = false);
    void copyDataFrom(Sound * sourceSound);

    // Raw data management
    bool isRawDataUnchanged();
    void getRawData(char *& rawData, uint32_t &rawDataLength);
    void setRawData(const char *rawData, uint32_t rawDataLength);

private:
    std::string _fileName;
    std::string _error;
    InfoSound _info;
    int16_t* _data16;
    uint8_t* _data24;
    char* _rawData;
    uint32_t _rawDataLength;
    SampleReader* _reader;
    float _peak; // Negative if not computed for the current data
    std::string _dataHash; // Empty if not computed for the current data

    void setData(int16_t* data16, uint8_t* data24, uint32_t length);
    void determineRootKey();
};

#endif // SOUND_H
