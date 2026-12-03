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

#ifndef SAMPLEREADER_H
#define SAMPLEREADER_H

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include "infosound.h"
#include "utils.h"

class SampleReader
{
public:
    enum SampleReaderResult
    {
        FILE_OK,
        FILE_NOT_FOUND,
        FILE_NOT_READABLE,
        FILE_CORRUPT,
        FILE_NOT_SUPPORTED
    };

    explicit SampleReader(std::string filename)
        : _filename(std::move(filename)), _result(FILE_OK) {}
    virtual ~SampleReader() = default;

    SampleReaderResult getInfo(InfoSound *info)
    {
        return withFile([&](std::ifstream &fi, uint64_t length) {
            return getInfo(fi, length, info);
        });
    }

    SampleReaderResult getRawData(char *&rawData, uint32_t &rawDataLength)
    {
        rawData = nullptr;
        rawDataLength = 0;
        return withFile([&](std::ifstream &fi, uint64_t length) {
            return getRawData(fi, length, rawData, rawDataLength);
        });
    }

    SampleReaderResult getData(int16_t *&data16, uint8_t *&data24, const char *rawData, uint32_t rawDataLength)
    {
        data16 = nullptr;
        data24 = nullptr;
        return withFile([&](std::ifstream &fi, uint64_t length) {
            return getData(fi, length, data16, data24, rawData, rawDataLength);
        });
    }

protected:
    const std::string &filename() const { return _filename; }

    virtual SampleReaderResult getInfo(std::ifstream &fi, uint64_t fileLength, InfoSound *info) = 0;
    virtual SampleReaderResult getRawData(std::ifstream &fi, uint64_t fileLength, char *&rawData, uint32_t &length) = 0;
    virtual SampleReaderResult getData(std::ifstream &fi, uint64_t fileLength, int16_t *&data16, uint8_t *&data24,
                                       const char *rawData, uint32_t rawDataLength) = 0;

private:
    template <typename Fn>
    SampleReaderResult withFile(Fn &&fn)
    {
        if (_result != FILE_OK)
            return _result;

        const std::filesystem::path p = Utils::pathFromUtf8(_filename);
        std::error_code ec;
        if (!std::filesystem::exists(p, ec))
        {
            _result = FILE_NOT_FOUND;
            return _result;
        }
        const uint64_t length = std::filesystem::file_size(p, ec);
        if (ec)
        {
            _result = FILE_NOT_READABLE;
            return _result;
        }
        std::ifstream fi(p, std::ios::binary);
        if (!fi.is_open())
        {
            _result = FILE_NOT_READABLE;
            return _result;
        }
        _result = fn(fi, length);
        return _result;
    }

    std::string _filename;
    SampleReaderResult _result;
};

#endif // SAMPLEREADER_H
