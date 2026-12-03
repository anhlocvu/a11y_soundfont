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

#include "samplewriterwav.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include "sampleutils.h"
#include "utils.h"

namespace
{
void writeLe16(std::ostream &out, uint16_t v)
{
    const char buf[2] = {
        static_cast<char>(v & 0xFFu),
        static_cast<char>((v >> 8) & 0xFFu)
    };
    out.write(buf, 2);
}

void writeLe32(std::ostream &out, uint32_t v)
{
    const char buf[4] = {
        static_cast<char>(v & 0xFFu),
        static_cast<char>((v >> 8) & 0xFFu),
        static_cast<char>((v >> 16) & 0xFFu),
        static_cast<char>((v >> 24) & 0xFFu)
    };
    out.write(buf, 4);
}
} // namespace

SampleWriterWav::SampleWriterWav(std::string fileName) :
    _fileName(std::move(fileName))
{
}

void SampleWriterWav::write(Sound * sound)
{
    write(sound, nullptr);
}

void SampleWriterWav::write(Sound * leftSound, Sound * rightSound)
{
    bool deleteLeft = false;
    bool deleteRight = false;

    // Get left data
    uint32_t sampleLengthLeft = 0;
    int16_t * data16Left = nullptr;
    uint8_t * data24Left = nullptr;
    leftSound->getData(sampleLengthLeft, data16Left, data24Left, false, false);
    uint32_t dwSmplRate = leftSound->getUInt32(champ_dwSampleRate);
    uint16_t wBps = static_cast<uint16_t>(leftSound->getUInt32(champ_bpsFile));

    // Possible right data
    uint32_t sampleLengthRight = 0;
    int16_t * data16Right = nullptr;
    uint8_t * data24Right = nullptr;
    if (rightSound != nullptr)
    {
        rightSound->getData(sampleLengthRight, data16Right, data24Right, false, false);

        // Maybe the sample rates don't match
        if (rightSound->getUInt32(champ_dwSampleRate) > dwSmplRate)
        {
            std::vector<float> fTmp = SampleUtils::int24ToFloat(data16Left, data24Left, sampleLengthLeft);
            fTmp = SampleUtils::resampleMono(fTmp, dwSmplRate, rightSound->getUInt32(champ_dwSampleRate));
            sampleLengthLeft = static_cast<uint32_t>(fTmp.size());
            SampleUtils::floatToInt24(fTmp, data16Left, data24Left);
            deleteLeft = true;
            dwSmplRate = rightSound->getUInt32(champ_dwSampleRate);
        }
        else if (rightSound->getUInt32(champ_dwSampleRate) < dwSmplRate)
        {
            std::vector<float> fTmp = SampleUtils::int24ToFloat(data16Right, data24Right, sampleLengthRight);
            fTmp = SampleUtils::resampleMono(fTmp, rightSound->getUInt32(champ_dwSampleRate), dwSmplRate);
            sampleLengthRight = static_cast<uint32_t>(fTmp.size());
            SampleUtils::floatToInt24(fTmp, data16Right, data24Right);
            deleteRight = true;
        }

        // Keep the best resolution
        if (rightSound->getUInt32(champ_bpsFile) > wBps)
            wBps = static_cast<uint16_t>(rightSound->getUInt32(champ_bpsFile));
    }

    // Data as arrays of integers
    std::vector<uint8_t> channel1;
    std::vector<uint8_t> channel2;
    if (wBps > 16)
    {
        wBps = 24;
        channel1 = convertTo24bit(data16Left, data24Left, sampleLengthLeft);
        channel2 = convertTo24bit(data16Right, data24Right, sampleLengthRight);
    }
    else
    {
        wBps = 16;
        channel1 = convertTo16bit(data16Left, sampleLengthLeft);
        channel2 = convertTo16bit(data16Right, sampleLengthRight);
    }

    if (deleteLeft)
    {
        delete [] data16Left;
        delete [] data24Left;
    }

    if (deleteRight)
    {
        delete [] data16Right;
        delete [] data24Right;
    }

    // Interleave data
    std::vector<uint8_t> baData;
    if (channel2.empty())
    {
        baData = std::move(channel1);
    }
    else
    {
        if (channel1.size() < channel2.size())
            channel1.resize(channel2.size(), 0);
        else if (channel1.size() > channel2.size())
            channel2.resize(channel1.size(), 0);
        baData = from2MonoTo1Stereo(std::move(channel1), std::move(channel2), wBps);
    }

    // Open output file
    std::ofstream out(Utils::pathFromUtf8(_fileName), std::ios::binary | std::ios::trunc);
    if (!out.is_open())
        return;

    const uint32_t dwTailleFmt = 18;
    uint32_t dwTailleSmpl = 36;
    const bool withLoop = (leftSound->getUInt32(champ_dwEndLoop) != 0);
    if (withLoop)
        dwTailleSmpl += 24;
    const uint32_t dwLength = static_cast<uint32_t>(baData.size());
    const uint32_t dwRiffSize = dwLength + dwTailleFmt + dwTailleSmpl + 12 + 8 + 8;

    // Header
    out.write("RIFF", 4);
    writeLe32(out, dwRiffSize);
    out.write("WAVE", 4);

    // FMT chunk
    out.write("fmt ", 4);
    writeLe32(out, dwTailleFmt);
    writeLe16(out, 1); // PCM
    const uint16_t wChannels = (rightSound == nullptr ? 1 : 2);
    writeLe16(out, wChannels);
    writeLe32(out, dwSmplRate);
    writeLe32(out, dwSmplRate * wChannels * wBps / 8);
    writeLe16(out, static_cast<uint16_t>(wChannels * wBps / 8));
    writeLe16(out, wBps);
    writeLe16(out, 0);

    // SMPL chunk
    out.write("smpl", 4);
    writeLe32(out, dwTailleSmpl);
    writeLe32(out, 0); // manufacturer
    writeLe32(out, 0); // product
    writeLe32(out, dwSmplRate > 0 ? (1000000000u / dwSmplRate) : 0u); // sample period

    int fineTune = -leftSound->getInt32(champ_chPitchCorrection);
    uint32_t rootKey = leftSound->getUInt32(champ_byOriginalPitch);
    if (fineTune > 100)
    {
        rootKey = std::min(127u, rootKey + 1);
        writeLe32(out, rootKey);
        writeLe32(out, static_cast<uint32_t>(static_cast<double>(fineTune - 100) / 50. * 0x80000000 + 0.5));
    }
    else if (fineTune < 0)
    {
        rootKey = static_cast<uint32_t>(std::max(0, static_cast<int>(rootKey) - 1));
        writeLe32(out, rootKey);
        writeLe32(out, static_cast<uint32_t>(static_cast<double>(fineTune + 100) / 50. * 0x80000000 + 0.5));
    }
    else
    {
        writeLe32(out, rootKey);
        writeLe32(out, static_cast<uint32_t>(static_cast<double>(fineTune) / 50. * 0x80000000 + 0.5));
    }
    writeLe32(out, 0); // smpte format
    writeLe32(out, 0); // smpte offset
    if (withLoop)
    {
        writeLe32(out, 1); // number of loops
        writeLe32(out, 0); // sampler data size after loops
        writeLe32(out, 1); // CUE point id
        writeLe32(out, 0); // loop forward
        writeLe32(out, leftSound->getUInt32(champ_dwStartLoop));
        writeLe32(out, leftSound->getUInt32(champ_dwEndLoop) - 1);
        writeLe32(out, 0); // fraction
        writeLe32(out, 0); // play count (infinite)
    }
    else
    {
        writeLe32(out, 0);
        writeLe32(out, 0);
    }

    // DATA chunk
    out.write("data", 4);
    writeLe32(out, dwLength);
    if (!baData.empty())
        out.write(reinterpret_cast<const char *>(baData.data()), static_cast<std::streamsize>(baData.size()));
    out.close();
}

std::vector<uint8_t> SampleWriterWav::convertTo16bit(int16_t * data16, uint32_t length)
{
    std::vector<uint8_t> dataDest;
    if (data16 != nullptr && length > 0)
    {
        dataDest.resize(static_cast<size_t>(length) * 2u);
        for (uint32_t i = 0; i < length; ++i)
        {
            const uint16_t u = static_cast<uint16_t>(data16[i]);
            dataDest[2u * i] = static_cast<uint8_t>(u & 0xFFu);
            dataDest[2u * i + 1u] = static_cast<uint8_t>((u >> 8) & 0xFFu);
        }
    }
    return dataDest;
}

std::vector<uint8_t> SampleWriterWav::convertTo24bit(int16_t * data16, uint8_t * data24, uint32_t length)
{
    std::vector<uint8_t> dataDest;
    if (data16 != nullptr && length > 0)
    {
        dataDest.resize(static_cast<size_t>(length) * 3u);
        for (uint32_t i = 0; i < length; i++)
        {
            dataDest[3u * i] = (data24 == nullptr ? 0 : data24[i]);
            dataDest[3u * i + 1u] = static_cast<uint8_t>(data16[i] & 0xFF);
            dataDest[3u * i + 2u] = static_cast<uint8_t>((data16[i] >> 8) & 0xFF);
        }
    }
    return dataDest;
}

std::vector<uint8_t> SampleWriterWav::from2MonoTo1Stereo(std::vector<uint8_t> baData1, std::vector<uint8_t> baData2, uint16_t wBps)
{
    if (baData1.size() < baData2.size())
        baData1.resize(baData2.size(), 0);
    else if (baData2.size() < baData1.size())
        baData2.resize(baData1.size(), 0);
    const size_t size = baData1.size();

    std::vector<uint8_t> baRet(2u * size);
    if (wBps == 24)
    {
        for (size_t i = 0; i < size / 3; i++)
        {
            baRet[6 * i] = baData1[3 * i];
            baRet[6 * i + 1] = baData1[3 * i + 1];
            baRet[6 * i + 2] = baData1[3 * i + 2];
            baRet[6 * i + 3] = baData2[3 * i];
            baRet[6 * i + 4] = baData2[3 * i + 1];
            baRet[6 * i + 5] = baData2[3 * i + 2];
        }
    }
    else
    {
        for (size_t i = 0; i < size / 2; i++)
        {
            baRet[4 * i] = baData1[2 * i];
            baRet[4 * i + 1] = baData1[2 * i + 1];
            baRet[4 * i + 2] = baData2[2 * i];
            baRet[4 * i + 3] = baData2[2 * i + 1];
        }
    }
    return baRet;
}
