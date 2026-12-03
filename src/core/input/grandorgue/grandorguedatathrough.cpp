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

#include "grandorguedatathrough.h"
#include "utils.h"
#include <algorithm>
#include <cstdlib>

GrandOrgueDataThrough::GrandOrgueDataThrough() :
    _maxGain(0),
    _currentBank(0),
    _currentPreset(-1)
{
}

void GrandOrgueDataThrough::setMaxRankGain(int rankId, double gain)
{
    auto it = _maxGainPerRank.find(rankId);
    if (it != _maxGainPerRank.end())
        it->second = std::max(it->second, gain);
    else
        _maxGainPerRank[rankId] = gain;
}

double GrandOrgueDataThrough::getMaxRankGain(int rankId)
{
    auto it = _maxGainPerRank.find(rankId);
    return it != _maxGainPerRank.end() ? it->second : 0.0;
}

void GrandOrgueDataThrough::finalizePreprocess()
{
    for (const auto &kv : _maxGainPerRank)
        if (kv.second > _maxGain)
            _maxGain = kv.second;
}

void GrandOrgueDataThrough::setSf2SmplId(const std::string &filePath, const std::vector<int> &sf2ElementIds, bool hasLoop)
{
    _smplIds[filePath] = sf2ElementIds;
    _hasLoop[filePath] = hasLoop;
}

bool GrandOrgueDataThrough::hasLoop(const std::string &filePath)
{
    auto it = _hasLoop.find(filePath);
    return it != _hasLoop.end() && it->second;
}

std::vector<int> GrandOrgueDataThrough::getSf2SmplId(const std::string &filePath)
{
    auto it = _smplIds.find(filePath);
    return it != _smplIds.end() ? it->second : std::vector<int>();
}

void GrandOrgueDataThrough::storeSampleName(const std::string &sampleName)
{
    _sampleNames.push_back(Utils::toLowerAscii(sampleName));
}

bool GrandOrgueDataThrough::sampleNameExists(const std::string &sampleName)
{
    std::string lower = Utils::toLowerAscii(sampleName);
    return std::find(_sampleNames.begin(), _sampleNames.end(), lower) != _sampleNames.end();
}

void GrandOrgueDataThrough::useNextBank()
{
    if (_currentPreset == -1)
        return;
    _currentBank++;
    _currentPreset = -1;
}

void GrandOrgueDataThrough::getNextBankPreset(int &bank, int &preset)
{
    _currentPreset++;
    if (_currentPreset >= 128)
    {
        _currentBank++;
        _currentPreset = 0;
    }

    bank = _currentBank;
    preset = _currentPreset;
}

bool GrandOrgueDataThrough::parseInt(const std::string &text, int &out)
{
    std::string trimmed = Utils::trim(text);
    if (trimmed.empty())
        return false;
    char * end = nullptr;
    long val = std::strtol(trimmed.c_str(), &end, 10);
    if (end == trimmed.c_str() || *end != '\0')
        return false;
    out = static_cast<int>(val);
    return true;
}

bool GrandOrgueDataThrough::parseUInt32(const std::string &text, uint32_t &out)
{
    std::string trimmed = Utils::trim(text);
    if (trimmed.empty() || trimmed[0] == '-')
        return false;
    char * end = nullptr;
    unsigned long val = std::strtoul(trimmed.c_str(), &end, 10);
    if (end == trimmed.c_str() || *end != '\0')
        return false;
    out = static_cast<uint32_t>(val);
    return true;
}

bool GrandOrgueDataThrough::parseDouble(const std::string &text, double &out)
{
    std::string trimmed = Utils::trim(text);
    if (trimmed.empty())
        return false;
    char * end = nullptr;
    double val = std::strtod(trimmed.c_str(), &end);
    if (end == trimmed.c_str() || *end != '\0')
        return false;
    out = val;
    return true;
}
