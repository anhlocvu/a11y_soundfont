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

#include "grandorguerank.h"
#include "grandorguepipe.h"
#include "grandorguedatathrough.h"
#include "soundfontmanager.h"
#include "utils.h"
#include <algorithm>
#include <cmath>

GrandOrgueRank::GrandOrgueRank(const std::string &rootDir, GrandOrgueDataThrough *godt, int id) :
    _rootDir(rootDir),
    _godt(godt),
    _id(id),
    _gain(0),
    _tuning(0),
    _instId(-1)
{
}

GrandOrgueRank::~GrandOrgueRank()
{
    for (auto &kv : _pipes)
        delete kv.second;
    _pipes.clear();
}

void GrandOrgueRank::readData(const std::string &keyIn, const std::string &value)
{
    if (keyIn.rfind("pipe", 0) == 0)
    {
        if (keyIn.size() < 7)
            return;

        // Extract the number of the pipe
        std::string key = keyIn.substr(4);
        int number = -1;
        if (!GrandOrgueDataThrough::parseInt(key.substr(0, 3), number) || number < 0)
            return;

        // Property
        std::string property = key.size() > 3 ? key.substr(3) : "#";

        // Store data
        if (_pipes.find(number) == _pipes.end())
            _pipes[number] = new GrandOrguePipe(_rootDir, _godt);
        _pipes[number]->readData(property, value);
    }
    else if (keyIn == "gain")
    {
        if (!GrandOrgueDataThrough::parseDouble(value, _gain))
            _gain = 0;
    }
    else if (keyIn == "amplitudelevel")
    {
        int amplitude = 0;
        if (GrandOrgueDataThrough::parseInt(value, amplitude))
            this->mergeAmplitude(amplitude);
    }
    else if (keyIn == "pitchtuning")
    {
        if (!GrandOrgueDataThrough::parseInt(value, _tuning))
            _tuning = 0;
    }
    else
        _properties[keyIn] = value;
}

void GrandOrgueRank::preProcess()
{
    if (!_pipes.empty())
    {
        // Include the gain and the tuning of the rank in the pipes
        for (const auto &kv : _pipes)
        {
            kv.second->addGain(_gain);
            kv.second->addTuning(_tuning);
        }

        // Maximum gain of the pipes
        bool first = true;
        double maxGain = 0;
        for (const auto &kv : _pipes)
        {
            if (first)
            {
                maxGain = kv.second->gain();
                first = false;
            }
            else
                maxGain = std::max(maxGain, kv.second->gain());
        }
        _godt->setMaxRankGain(_id, maxGain);
    }
}

EltID GrandOrgueRank::process(SoundfontManager * sm, int sf2Index, int indexOfFirstSample, int keyOfFirstSample)
{
    // At least one valid pipe?
    if (!isValid())
        return EltID();

    // Already written?
    if (_instId != -1)
        return EltID(elementInst, sf2Index, _instId);

    // New instrument
    EltID idInst(elementInst, sf2Index);
    _instId = idInst.indexElt = sm->add(idInst);

    // Name
    auto nameIt = _properties.find("name");
    sm->set(idInst, champ_name, nameIt != _properties.end() ? nameIt->second : std::string("untitled"));

    // Instrument gain
    AttributeValue val;
    val.wValue = static_cast<uint16_t>(10. * (_gain - _godt->getMaxGain()) / DB_SF2_TO_REAL_DB + 0.5);
    sm->set(idInst, champ_initialAttenuation, val);

    // Instrument tuning
    int fineTune = _tuning % 100;
    int coarseTune = _tuning / 100;
    if (fineTune > 50)
    {
        fineTune -= 100;
        coarseTune += 1;
    }
    else if (fineTune < -50)
    {
        fineTune += 100;
        coarseTune -= 1;
    }
    val.shValue = static_cast<int16_t>(fineTune);
    sm->set(idInst, champ_fineTune, val);
    val.shValue = static_cast<int16_t>(coarseTune);
    sm->set(idInst, champ_coarseTune, val);

    // Disable default modulators
    disableModulators(sm, idInst);

    // Associate samples
    bool withLoop = false;
    for (const auto &kv : _pipes)
    {
        kv.second->process(idInst, kv.first - indexOfFirstSample + keyOfFirstSample);
        withLoop |= _godt->hasLoop(_rootDir + "/" + kv.second->getRelativePath());
    }
    auto percIt = _properties.find("percussive");
    if (percIt != _properties.end() && Utils::toLowerAscii(percIt->second) == "y")
        withLoop = false;

    // Loop mode
    val.wValue = withLoop ? 1 : 0;
    sm->set(idInst, champ_sampleModes, val);

    // Simplifications
    sm->simplify(idInst, champ_fineTune);
    sm->simplify(idInst, champ_coarseTune);
    sm->simplify(idInst, champ_initialAttenuation);
    sm->simplify(idInst, champ_sampleModes);

    return idInst;
}

void GrandOrgueRank::mergeAmplitude(int amplitude)
{
    // Translate into a gain in dB
    double coef = 0.01 * static_cast<double>(amplitude);
    _gain += 20. * std::log10(coef);
}

bool GrandOrgueRank::isValid()
{
    // The rank must have at least one valid pipe
    for (const auto &kv : _pipes)
        if (kv.second->isValid())
            return true;
    return false;
}

void GrandOrgueRank::disableModulators(SoundfontManager * sm, EltID idInst)
{
    EltID idMod(elementInstMod, idInst.indexSf2, idInst.indexElt);
    AttributeValue val;

    // Disable "MIDI Note-On Velocity to Initial Attenuation"
    idMod.indexMod = sm->add(idMod);
    val.sfModValue = SFModulator(GeneralController::GC_noteOnVelocity, ModType::typeConcave, true, false);
    sm->set(idMod, champ_sfModSrcOper, val);
    val.wValue = champ_initialAttenuation;
    sm->set(idMod, champ_sfModDestOper, val);
    val.wValue = 0;
    sm->set(idMod, champ_modAmount, val);
    val.sfModValue = SFModulator(GeneralController::GC_noController, ModType::typeLinear, false, false);
    sm->set(idMod, champ_sfModAmtSrcOper, val);
    val.sfTransValue = SFTransform::linear;
    sm->set(idMod, champ_sfModTransOper, val);

    // Disable "MIDI Note-On Velocity to Filter Cutoff"
    idMod.indexMod = sm->add(idMod);
    val.sfModValue = SFModulator(GeneralController::GC_noteOnVelocity, ModType::typeLinear, true, false);
    sm->set(idMod, champ_sfModSrcOper, val);
    val.wValue = champ_initialFilterFc;
    sm->set(idMod, champ_sfModDestOper, val);
    val.wValue = 0;
    sm->set(idMod, champ_modAmount, val);
    val.sfModValue = SFModulator(GeneralController::GC_noController, ModType::typeLinear, false, false);
    sm->set(idMod, champ_sfModAmtSrcOper, val);
    val.sfTransValue = SFTransform::linear;
    sm->set(idMod, champ_sfModTransOper, val);
}
