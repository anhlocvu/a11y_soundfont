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

#include "samplereaderfile.h"
#include "samplefilereader.h"

SampleReader::SampleReaderResult SampleReaderFile::getInfo(std::ifstream &, uint64_t, InfoSound *info)
{
    info->reset();
    _info = info;
    return launchDecoder(nullptr, nullptr);
}

SampleReader::SampleReaderResult SampleReaderFile::getRawData(std::ifstream &, uint64_t, char *&rawData, uint32_t &length)
{
    rawData = nullptr;
    length = 0;
    return FILE_OK;
}

SampleReader::SampleReaderResult SampleReaderFile::getData(std::ifstream &, uint64_t, int16_t *&data16, uint8_t *&data24,
                                                           const char *, uint32_t)
{
    data16 = new int16_t[_info->dwLength];
    data24 = new uint8_t[_info->dwLength];
    return launchDecoder(data16, data24);
}

SampleReader::SampleReaderResult SampleReaderFile::launchDecoder(int16_t *data16, uint8_t *data24)
{
    std::unique_ptr<SampleFileReader> reader = SampleFileReader::open(Utils::pathFromUtf8(filename()));
    if (reader == nullptr)
        return SampleReader::FILE_NOT_SUPPORTED;

    SampleFileReader::Info info;
    reader->getInfo(info);
    _info->wChannels = info.channels;
    _info->dwSampleRate = info.sampleRate;
    _info->dwLength = info.length;
    _info->rawDataAvailable = false;
    if (info.hasInstrument)
    {
        _info->dwRootKey = info.rootKey;
        _info->iFineTune = info.fineTune;
        for (const std::pair<uint32_t, uint32_t> &loop : info.loops)
            _info->loops.emplace_back(loop.first, loop.second);
    }

    if (data16 != nullptr)
        reader->readChannel(_info->wChannel, _info->dwLength, data16, data24);

    return SampleReader::FILE_OK;
}
