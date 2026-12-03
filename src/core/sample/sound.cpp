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

#include "sound.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <regex>
#include "samplereader.h"
#include "samplereaderfactory.h"
#include "sampleutils.h"
#include "utils.h"

namespace
{
class Sha1Hasher
{
public:
    Sha1Hasher() { reset(); }

    void reset()
    {
        _state = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u};
        _totalBytes = 0;
        _bufLen = 0;
    }

    void update(const uint8_t *data, size_t len)
    {
        _totalBytes += len;
        size_t i = 0;
        if (_bufLen > 0)
        {
            const size_t take = std::min(len, 64 - _bufLen);
            std::memcpy(_buf.data() + _bufLen, data, take);
            _bufLen += take;
            i += take;
            if (_bufLen == 64)
            {
                processBlock(_buf.data());
                _bufLen = 0;
            }
        }
        while (i + 64 <= len)
        {
            processBlock(data + i);
            i += 64;
        }
        if (i < len)
        {
            _bufLen = len - i;
            std::memcpy(_buf.data(), data + i, _bufLen);
        }
    }

    std::string digest()
    {
        const uint64_t totalBits = _totalBytes * 8u;
        const uint8_t padStart = 0x80;
        update(&padStart, 1);
        const uint8_t zero = 0x00;
        while (_bufLen != 56)
            update(&zero, 1);

        uint8_t lenBytes[8];
        for (int k = 0; k < 8; ++k)
            lenBytes[7 - k] = static_cast<uint8_t>((totalBits >> (k * 8)) & 0xFFu);
        update(lenBytes, 8);

        std::string out(20, '\0');
        for (size_t i = 0; i < 5; ++i)
        {
            out[i * 4 + 0] = static_cast<char>((_state[i] >> 24) & 0xFFu);
            out[i * 4 + 1] = static_cast<char>((_state[i] >> 16) & 0xFFu);
            out[i * 4 + 2] = static_cast<char>((_state[i] >> 8) & 0xFFu);
            out[i * 4 + 3] = static_cast<char>(_state[i] & 0xFFu);
        }
        return out;
    }

private:
    static inline uint32_t rotl(uint32_t x, uint32_t n) { return (x << n) | (x >> (32 - n)); }

    void processBlock(const uint8_t *block)
    {
        uint32_t w[80];
        for (int i = 0; i < 16; ++i)
        {
            w[i] = (static_cast<uint32_t>(block[i * 4]) << 24) |
                   (static_cast<uint32_t>(block[i * 4 + 1]) << 16) |
                   (static_cast<uint32_t>(block[i * 4 + 2]) << 8) |
                   static_cast<uint32_t>(block[i * 4 + 3]);
        }
        for (int i = 16; i < 80; ++i)
            w[i] = rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);

        uint32_t a = _state[0];
        uint32_t b = _state[1];
        uint32_t c = _state[2];
        uint32_t d = _state[3];
        uint32_t e = _state[4];

        for (int i = 0; i < 80; ++i)
        {
            uint32_t f = 0, k = 0;
            if (i < 20)
            {
                f = (b & c) | ((~b) & d);
                k = 0x5A827999u;
            }
            else if (i < 40)
            {
                f = b ^ c ^ d;
                k = 0x6ED9EBA1u;
            }
            else if (i < 60)
            {
                f = (b & c) | (b & d) | (c & d);
                k = 0x8F1BBCDCu;
            }
            else
            {
                f = b ^ c ^ d;
                k = 0xCA62C1D6u;
            }
            const uint32_t temp = rotl(a, 5) + f + e + k + w[i];
            e = d;
            d = c;
            c = rotl(b, 30);
            b = a;
            a = temp;
        }

        _state[0] += a;
        _state[1] += b;
        _state[2] += c;
        _state[3] += d;
        _state[4] += e;
    }

    std::array<uint32_t, 5> _state{};
    std::array<uint8_t, 64> _buf{};
    uint64_t _totalBytes = 0;
    size_t _bufLen = 0;
};
} // namespace

Sound::Sound() :
    _fileName(""),
    _data16(nullptr),
    _data24(nullptr),
    _rawData(nullptr),
    _rawDataLength(0),
    _reader(nullptr),
    _peak(-1.0f)
{}

Sound::~Sound()
{
    delete _reader;

    delete [] _data16;
    _data16 = nullptr;

    delete [] _data24;
    _data24 = nullptr;

    delete [] _rawData;
    _rawData = nullptr;
}

bool Sound::setFileName(const std::string &fileName, bool tryFindRootKey)
{
    _fileName = fileName;
    bool isOk = false;

    if (_reader != nullptr)
        delete _reader;
    _reader = SampleReaderFactory::getSampleReader(_fileName);

    if (_reader != nullptr)
    {
        SampleReader::SampleReaderResult result = _reader->getInfo(&_info);
        switch (result)
        {
        case SampleReader::FILE_CORRUPT:
            _error = "Corrupted file: \"" + _fileName + "\"";
            break;
        case SampleReader::FILE_NOT_FOUND:
            _error = "Cannot find file \"" + _fileName + "\"";
            break;
        case SampleReader::FILE_NOT_READABLE:
            _error = "Cannot open file \"" + _fileName + "\"";
            break;
        case SampleReader::FILE_NOT_SUPPORTED:
            _error = "File not supported: \"" + _fileName + "\"";
            break;
        case SampleReader::FILE_OK:
            isOk = true;
            break;
        }
    }
    else
        _info.reset();

    if (!_info.pitchDefined && tryFindRootKey)
        determineRootKey();

    return isOk;
}

void Sound::getData(uint32_t &sampleLength, int16_t* &data16, uint8_t* &data24, bool forceReload, bool getCopy)
{
    loadSample(forceReload);
    sampleLength = (_data16 == nullptr) ? 0 : _info.dwLength;

    if (getCopy && _data16 != nullptr)
    {
        int16_t* copy16 = new int16_t[_info.dwLength];
        std::memcpy(copy16, _data16, _info.dwLength * sizeof(int16_t));
        data16 = copy16;
    }
    else
        data16 = _data16;

    if (getCopy && _data24 != nullptr)
    {
        uint8_t* copy24 = new uint8_t[_info.dwLength];
        std::memcpy(copy24, _data24, _info.dwLength * sizeof(uint8_t));
        data24 = copy24;
    }
    else
        data24 = _data24;
}

float Sound::getPeak()
{
    if (_peak < 0.0f)
    {
        loadSample();
        int32_t max = 0;
        if (_data16 != nullptr)
        {
            for (uint32_t i = 0; i < _info.dwLength; i++)
            {
                int32_t value = static_cast<int32_t>(_data16[i]) * 256 + (_data24 == nullptr ? 0 : _data24[i]);
                if (value < 0)
                    value = -value;
                if (value > max)
                    max = value;
            }
        }
        _peak = static_cast<float>(max) / 8388608.0f;
    }
    return _peak;
}

std::string Sound::getDataHash()
{
    if (_dataHash.empty())
    {
        Sha1Hasher hash;
        if (this->isRawDataUnchanged())
        {
            char * rawData = nullptr;
            uint32_t rawDataLength = 0;
            this->getRawData(rawData, rawDataLength);
            if (rawDataLength == 0 || rawData == nullptr)
                return _dataHash;
            hash.update(reinterpret_cast<const uint8_t *>(rawData), rawDataLength);
        }
        else
        {
            loadSample();
            if (_data16 == nullptr || _info.dwLength == 0)
                return _dataHash;
            hash.update(reinterpret_cast<const uint8_t *>(_data16), _info.dwLength * sizeof(int16_t));

            if (_data24 != nullptr)
            {
                for (uint32_t i = 0; i < _info.dwLength; i++)
                {
                    if (_data24[i] != 0)
                    {
                        hash.update(_data24, _info.dwLength);
                        break;
                    }
                }
            }
        }

        _dataHash = hash.digest();
    }
    return _dataHash;
}

std::vector<float> Sound::getDataFloat(bool forceReload)
{
    uint32_t sampleLength = 0;
    int16_t* data16 = nullptr;
    uint8_t* data24 = nullptr;
    this->getData(sampleLength, data16, data24, forceReload, false);
    return SampleUtils::int24ToFloat(data16, data24, sampleLength);
}

uint32_t Sound::getUInt32(AttributeType champ)
{
    uint32_t result = 0;
    switch (champ)
    {
    case champ_dwStart16:
        result = _info.dwStart;
        break;
    case champ_dwStart24:
        result = _info.dwStart2;
        break;
    case champ_dwLength:
        if (_info.rawDataAvailable && _data16 == nullptr)
            loadSample();
        result = _info.dwLength;
        break;
    case champ_dwStartLoop:
        result = _info.loops.empty() ? 0 : _info.loops[0].first;
        break;
    case champ_dwEndLoop:
        result = _info.loops.empty() ? 0 : _info.loops[0].second;
        break;
    case champ_dwSampleRate:
        result = _info.dwSampleRate;
        break;
    case champ_bpsFile:
        result = _info.wBpsFile;
        break;
    case champ_wChannel:
        result = _info.wChannel;
        break;
    case champ_wChannels:
        result = _info.wChannels;
        break;
    case champ_byOriginalPitch:
        result = _info.dwRootKey;
        break;
    case champ_pitchDefined:
        result = (_info.pitchDefined ? 1 : 0);
        break;
    case champ_rawDataAvailable:
        result = (_info.rawDataAvailable ? 1 : 0);
        break;
    default:
        break;
    }
    return result;
}

int32_t Sound::getInt32(AttributeType champ)
{
    int32_t result = 0;
    switch (champ)
    {
    case champ_chPitchCorrection:
        result = -_info.iFineTune;
        break;
    default:
        break;
    }
    return result;
}

void Sound::setData(int16_t* data16, uint8_t* data24, uint32_t length)
{
    delete [] _rawData;
    _rawData = nullptr;
    _peak = -1.0f;
    _dataHash.clear();

    if (_data16 != nullptr && length == _info.dwLength)
    {
        if (data16 == nullptr)
            _data16 = nullptr;
        else
        {
            std::memcpy(_data16, data16, length * sizeof(int16_t));
            delete [] data16;
        }
    }
    else
    {
        delete [] _data16;
        _data16 = data16;
    }

    if (_data24 != nullptr && length == _info.dwLength)
    {
        if (data24 == nullptr)
            _data24 = nullptr;
        else
        {
            std::memcpy(_data24, data24, length * sizeof(uint8_t));
            delete [] data24;
        }
    }
    else
    {
        delete [] _data24;
        _data24 = data24;
    }

    _info.dwLength = length;
}

void Sound::setDataFloat(const std::vector<float> &data)
{
    int16_t * data16 = nullptr;
    uint8_t * data24 = nullptr;
    SampleUtils::floatToInt24(data, data16, data24);
    setData(data16, data24, static_cast<uint32_t>(data.size()));
}

void Sound::set(AttributeType champ, AttributeValue value)
{
    switch (champ)
    {
    case champ_dwStart16:
        _info.dwStart = value.dwValue;
        break;
    case champ_dwStart24:
        _info.dwStart2 = value.dwValue;
        break;
    case champ_dwLength:
        _info.dwLength = value.dwValue;
        break;
    case champ_dwStartLoop:
        if (_info.loops.empty())
            _info.loops.emplace_back(value.dwValue, value.dwValue);
        else
            _info.loops[0].first = value.dwValue;
        break;
    case champ_dwEndLoop:
        if (_info.loops.empty())
            _info.loops.emplace_back(value.dwValue, value.dwValue);
        else
            _info.loops[0].second = value.dwValue;
        break;
    case champ_dwSampleRate:
        _info.dwSampleRate = value.dwValue;
        break;
    case champ_wChannel:
        _info.wChannel = value.wValue;
        break;
    case champ_wChannels:
        _info.wChannels = value.wValue;
        break;
    case champ_bpsFile:
        _info.wBpsFile = value.wValue;
        break;
    case champ_byOriginalPitch:
        _info.dwRootKey = value.bValue;
        break;
    case champ_chPitchCorrection:
        _info.iFineTune = -value.cValue;
        break;
    case champ_rawDataAvailable:
        _info.rawDataAvailable = value.cValue ? true : false;
        break;
    default:
        break;
    }
}

void Sound::determineRootKey()
{
    const std::string fileNameOnly = Utils::pathFromUtf8(_fileName).filename().u8string();
    const size_t firstDot = fileNameOnly.find('.');
    const std::string base = Utils::toLowerAscii(firstDot == std::string::npos ? fileNameOnly : fileNameOnly.substr(0, firstDot));

    static const std::regex keyNameRegex("([a-g])([#b]?)(-?[0-9]+)");
    bool keyFound = false;
    unsigned int key = 0;
    std::smatch match;
    if (std::regex_search(base, match, keyNameRegex))
    {
        switch (match[1].str()[0])
        {
        case 'c': key = 0; break;
        case 'd': key = 2; break;
        case 'e': key = 4; break;
        case 'f': key = 5; break;
        case 'g': key = 7; break;
        case 'a': key = 9; break;
        case 'b': key = 11; break;
        default: break;
        }
        int midiKey = static_cast<int>(key);
        if (match[2].str() == "b")
            midiKey--;
        else if (match[2].str() == "#")
            midiKey++;
        midiKey += 12 * (1 + std::stoi(match[3].str()));

        if (midiKey > 0 && midiKey < 128)
        {
            key = static_cast<unsigned int>(midiKey);
            keyFound = true;
        }
    }

    if (!keyFound)
    {
        std::vector<std::string> nums;
        std::string cur;
        for (unsigned char c : base)
        {
            if (std::isdigit(c))
                cur.push_back(static_cast<char>(c));
            else if (!cur.empty())
            {
                nums.push_back(cur);
                cur.clear();
            }
        }
        if (!cur.empty())
            nums.push_back(cur);

        if (!nums.empty())
        {
            const unsigned long parsed = std::strtoul(nums.back().c_str(), nullptr, 10);
            if (parsed < 128)
            {
                key = static_cast<unsigned int>(parsed);
                keyFound = true;
            }
        }
    }

    if (keyFound)
    {
        _info.dwRootKey = key;
        _info.pitchDefined = true;
    }
}

void Sound::loadSample(bool forceReload)
{
    if ((_data16 != nullptr && !forceReload) || _reader == nullptr)
        return;

    if (forceReload)
    {
        delete [] _rawData;
        _rawData = nullptr;
        _rawDataLength = 0;

        uint32_t oldLength = _info.dwLength;
        uint16_t channel = _info.wChannel;

        _reader->getInfo(&_info);
        _info.wChannel = channel;

        if (_info.rawDataAvailable)
            _reader->getRawData(_rawData, _rawDataLength);

        int16_t* newData16 = nullptr;
        uint8_t* newData24 = nullptr;
        _reader->getData(newData16, newData24, _rawData, _rawDataLength);

        uint32_t newLength = _info.dwLength;
        _info.dwLength = oldLength;
        this->setData(newData16, newData24, newLength);
    }
    else if (_data16 == nullptr)
    {
        if (_info.rawDataAvailable && _rawData == nullptr)
            _reader->getRawData(_rawData, _rawDataLength);
        _reader->getData(_data16, _data24, _rawData, _rawDataLength);
        _peak = -1.0f;
    }
}

bool Sound::isRawDataUnchanged()
{
    return _info.rawDataAvailable && (_data16 == nullptr || _rawData != nullptr);
}

void Sound::getRawData(char* &rawData, uint32_t &rawDataLength)
{
    if (_info.rawDataAvailable && _rawData == nullptr)
        _reader->getRawData(_rawData, _rawDataLength);

    rawData = _rawData;
    rawDataLength = (rawData == nullptr) ? 0 : _rawDataLength;
}

void Sound::setRawData(const char * rawData, uint32_t rawDataLength)
{
    delete [] _data16;
    _data16 = nullptr;
    delete [] _data24;
    _data24 = nullptr;
    delete [] _rawData;
    _rawData = new char[rawDataLength];
    std::memcpy(_rawData, rawData, rawDataLength);
    _rawDataLength = rawDataLength;
    _info.rawDataAvailable = true;
    _peak = -1.0f;
    _dataHash.clear();
}

void Sound::copyDataFrom(Sound * sourceSound)
{
    _info.rawDataAvailable = false;
    if (sourceSound->isRawDataUnchanged())
    {
        char * rawData = nullptr;
        uint32_t rawDataLength = 0;
        sourceSound->getRawData(rawData, rawDataLength);

        if (rawData != nullptr && rawDataLength > 0)
        {
            _rawData = new char[rawDataLength];
            std::memcpy(this->_rawData, rawData, rawDataLength);
            _rawDataLength = rawDataLength;
            _info.rawDataAvailable = true;
        }
    }

    uint32_t sampleLength = 0;
    sourceSound->getData(sampleLength, _data16, _data24, false, true);
    _info.dwLength = sampleLength;
    _peak = -1.0f;
    _dataHash.clear();
}
