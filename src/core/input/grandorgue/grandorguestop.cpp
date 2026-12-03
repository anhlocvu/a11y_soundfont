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

#include "grandorguestop.h"
#include "grandorguepipe.h"
#include "grandorguedatathrough.h"
#include "grandorgueranklink.h"
#include "soundfontmanager.h"
#include "utils.h"
#include <algorithm>

GrandOrgueStop::GrandOrgueStop(const std::string &rootDir, GrandOrgueDataThrough *godt, int id) :
    _rootDir(rootDir),
    _godt(godt),
    _anonymousRank(rootDir, godt, -id), // Stops are also a rank and have a negative id
    _writtenInSf2(false)
{
}

GrandOrgueStop::~GrandOrgueStop()
{
    for (auto &kv : _rankLinks)
        delete kv.second;
    _rankLinks.clear();
}

void GrandOrgueStop::readData(const std::string &keyIn, const std::string &value)
{
    if (keyIn.rfind("rank", 0) == 0)
    {
        if (keyIn.size() < 7)
            return;

        // Extract the number of the rank
        std::string key = keyIn.substr(4);
        int number = -1;
        if (!GrandOrgueDataThrough::parseInt(key.substr(0, 3), number) || number < 0)
            return;

        // Property
        std::string property = key.size() > 3 ? key.substr(3) : "#";

        // Store data
        if (_rankLinks.find(number) == _rankLinks.end())
            _rankLinks[number] = new GrandOrgueRankLink();
        _rankLinks[number]->readData(property, value);
    }
    else if (keyIn.rfind("switch", 0) == 0)
    {
        if (keyIn.size() < 9)
            return;

        // If it's followed by a number
        int number = -1;
        if (GrandOrgueDataThrough::parseInt(keyIn.substr(6), number) && number >= 0)
        {
            // Add the switch number, written in the value
            int swNum = -1;
            if (GrandOrgueDataThrough::parseInt(value, swNum) && swNum >= 0 &&
                std::find(_switches.begin(), _switches.end(), swNum) == _switches.end())
                _switches.push_back(swNum);
        }
    }
    else
    {
        // Fill the rank
        _anonymousRank.readData(keyIn, value);

        // Also store the properties that could be useful for the stop
        if (keyIn.rfind("pipe", 0) != 0)
            _properties[keyIn] = value;
    }
}

bool GrandOrgueStop::isValid()
{
    if (_anonymousRank.isValid())
        return true;
    for (const auto &kv : _rankLinks)
        if (kv.second->getRankId() >= 0)
            return true;
    return false;
}

void GrandOrgueStop::preProcess()
{
    // First key of the stop
    int firstKey = 36;
    auto it = _properties.find("firstaccessiblepipelogicalkeynumber");
    if (it != _properties.end())
    {
        int val1 = 0;
        if (GrandOrgueDataThrough::parseInt(it->second, val1))
            firstKey = val1 + 35;
    }

    // Pre-process all elements
    _anonymousRank.preProcess();
    for (const auto &kv : _rankLinks)
        kv.second->preProcess(firstKey);
}

void GrandOrgueStop::process(SoundfontManager * sm, int sf2Index, std::map<int, GrandOrgueRank*> &ranks, int presetId)
{
    if (!isValid())
        return;

    // If this stop is already written by a switch, and if this stop is not normally displayed, skip it
    auto dispIt = _properties.find("displayed");
    if (_writtenInSf2 && dispIt != _properties.end() && Utils::toLowerAscii(dispIt->second) == "n")
        return;

    EltID idPrst(elementPrst, sf2Index);
    if (presetId == -1)
    {
        // Create a new preset
        idPrst.typeElement = elementPrst;
        idPrst.indexElt = sm->add(idPrst);

        // Name
        auto nameIt = _properties.find("name");
        sm->set(idPrst, champ_name, nameIt != _properties.end() ? nameIt->second : std::string("untitled"));

        // Bank and preset numbers
        int bank = 0, preset = 0;
        _godt->getNextBankPreset(bank, preset);
        AttributeValue value;
        value.wValue = static_cast<uint16_t>(bank);
        sm->set(idPrst, champ_wBank, value);
        value.wValue = static_cast<uint16_t>(preset);
        sm->set(idPrst, champ_wPreset, value);
    }
    else
        idPrst.indexElt = presetId;

    // Possibly associate the pipes that are directly included in the stop
    RangesType defaultRange = getDefaultKeyRange();
    if (_anonymousRank.isValid())
    {
        EltID idInst = _anonymousRank.process(sm, sf2Index, getFirstPipeNumber(),
                                              defaultRange.byLo != 0 ? defaultRange.byLo : 36);

        // Link the instrument to the preset
        EltID idPrstInst(elementPrstInst, idPrst.indexSf2, idPrst.indexElt);
        idPrstInst.indexElt2 = sm->add(idPrstInst);
        AttributeValue val;
        val.wValue = static_cast<uint16_t>(idInst.indexElt);
        sm->set(idPrstInst, champ_instrument, val);

        // Range
        if (defaultRange.byLo != 0 || defaultRange.byHi != 127)
        {
            AttributeValue rangeVal;
            rangeVal.rValue = defaultRange;
            sm->set(idPrstInst, champ_keyRange, rangeVal);
        }
    }

    // Possibly link to specific ranks
    for (const auto &kv : _rankLinks)
    {
        GrandOrgueRankLink * link = kv.second;
        if (link->getRankId() == -1 || ranks.find(link->getRankId()) == ranks.end())
            continue;

        // Create an instrument
        RangesType keyRange = link->getKeyRange();
        EltID idInst = ranks[link->getRankId()]->process(sm, idPrst.indexSf2, link->getFirstPipeIndex(),
                                                         keyRange.byLo > 0 ? keyRange.byLo : 36);
        if (idInst.indexElt == -1)
            continue; // Skip the invalid instrument

        // Link it to the preset
        EltID idPrstInst(elementPrstInst, idPrst.indexSf2, idPrst.indexElt);
        idPrstInst.indexElt2 = sm->add(idPrstInst);
        AttributeValue val;
        val.wValue = static_cast<uint16_t>(idInst.indexElt);
        sm->set(idPrstInst, champ_instrument, val);

        // Keyrange
        if (keyRange.byLo != 0 || keyRange.byHi != 127)
        {
            AttributeValue rangeVal;
            rangeVal.rValue = keyRange;
            sm->set(idPrstInst, champ_keyRange, rangeVal);
        }
    }

    _writtenInSf2 = true;
}

int GrandOrgueStop::getFirstPipeNumber()
{
    int result = 1;
    auto it = _properties.find("firstaccessiblepipelogicalpipenumber");
    if (it != _properties.end())
    {
        int parsed = 1;
        if (GrandOrgueDataThrough::parseInt(it->second, parsed))
            result = parsed;
    }
    return result;
}

RangesType GrandOrgueStop::getDefaultKeyRange()
{
    RangesType defaultRange;
    defaultRange.byLo = 0;
    defaultRange.byHi = 127;

    auto itFirst = _properties.find("firstaccessiblepipelogicalkeynumber");
    auto itCount = _properties.find("numberofaccessiblepipes");
    if (itFirst != _properties.end() && itCount != _properties.end())
    {
        int val1 = 0, val2 = 0;
        if (!GrandOrgueDataThrough::parseInt(itFirst->second, val1) ||
            !GrandOrgueDataThrough::parseInt(itCount->second, val2))
            return defaultRange;
        val1 += 35;
        val2 += val1 - 1;
        if (val1 >= 0 && val2 >= 0 && val1 < 128 && val2 < 128)
        {
            defaultRange.byLo = static_cast<uint8_t>(val1);
            defaultRange.byHi = static_cast<uint8_t>(val2);
        }
    }

    return defaultRange;
}

bool GrandOrgueStop::isTriggeredByThisSwitch(int switchNumber)
{
    return _switches.size() == 1 && _switches[0] == switchNumber;
}
