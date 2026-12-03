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

#include "sfzparamlist.h"
#include "soundfontmanager.h"
#include <algorithm>
#include <cmath>

SfzParamList::SfzParamList(SoundfontManager * sf2, EltID id)
{
    if (id.typeElement == elementPrstInst)
    {
        // Load a preset
        loadAttributes(sf2, EltID(elementPrstInstGen, id.indexSf2, id.indexElt, id.indexElt2));
        loadModulators(sf2, EltID(elementPrstInstMod, id.indexSf2, id.indexElt, id.indexElt2));

        // Take into account the global parameters
        loadAttributes(sf2, EltID(elementPrstGen, id.indexSf2, id.indexElt));
        loadModulators(sf2, EltID(elementPrstMod, id.indexSf2, id.indexElt));
    }
}

SfzParamList::SfzParamList(SoundfontManager * sf2, SfzParamList * paramPrst, EltID idInst)
{
    auto containsAttr = [this](AttributeType a) { return findAttribute(a) != -1; };
    auto removeAttrAt = [this](int idx) {
        _attributes.erase(_attributes.begin() + idx);
        _attributeValues.erase(_attributeValues.begin() + idx);
    };

    if (idInst.typeElement == elementInst)
    {
        // Load the global parameters of an instrument
        loadAttributes(sf2, EltID(elementInstGen, idInst.indexSf2, idInst.indexElt));
        loadModulators(sf2, EltID(elementInstMod, idInst.indexSf2, idInst.indexElt));
    }
    else if (idInst.typeElement == elementInstSmpl)
    {
        // Load the parameters of a division in an instrument
        loadAttributes(sf2, EltID(elementInstSmplGen, idInst.indexSf2, idInst.indexElt, idInst.indexElt2));
        loadModulators(sf2, EltID(elementInstSmplMod, idInst.indexSf2, idInst.indexElt, idInst.indexElt2));

        // Take into account the global parameters for this instrument
        loadAttributes(sf2, EltID(elementInstGen, idInst.indexSf2, idInst.indexElt));
        loadModulators(sf2, EltID(elementInstMod, idInst.indexSf2, idInst.indexElt));

        // Properties of the linked sample
        EltID idSmpl = EltID(elementSmpl, idInst.indexSf2, sf2->get(idInst, champ_sampleID).wValue);
        if (!containsAttr(champ_overridingRootKey))
        {
            _attributes.push_back(champ_overridingRootKey);
            _attributeValues.push_back(sf2->get(idSmpl, champ_byOriginalPitch).bValue);
        }

        int fineTuneSample = sf2->get(idSmpl, champ_chPitchCorrection).cValue;
        if (fineTuneSample != 0)
        {
            int idx = findAttribute(champ_fineTune);
            if (idx != -1)
                _attributeValues[static_cast<size_t>(idx)] += fineTuneSample;
            else
            {
                _attributes.push_back(champ_fineTune);
                _attributeValues.push_back(fineTuneSample);
            }
        }

        // Adapt the offsets
        mix(champ_startAddrsCoarseOffset, champ_startAddrsOffset);
        mix(champ_endAddrsCoarseOffset, champ_endAddrsOffset, sf2->get(idSmpl, champ_dwLength).dwValue);
        mix(champ_startloopAddrsCoarseOffset, champ_startloopAddrsOffset, sf2->get(idSmpl, champ_dwStartLoop).dwValue);
        mix(champ_endloopAddrsCoarseOffset, champ_endloopAddrsOffset, sf2->get(idSmpl, champ_dwEndLoop).dwValue);

        // Delete start and end loop if same value
        if (containsAttr(champ_startloopAddrsOffset) && containsAttr(champ_endloopAddrsOffset))
        {
            double startLoop = _attributeValues.at(static_cast<size_t>(findAttribute(champ_startloopAddrsOffset)));
            double endLoop = _attributeValues.at(static_cast<size_t>(findAttribute(champ_endloopAddrsOffset)));
            if (startLoop == endLoop)
            {
                removeAttrAt(findAttribute(champ_startloopAddrsOffset));
                removeAttrAt(findAttribute(champ_endloopAddrsOffset));
            }
        }

        // Remove offsets if the full sample length is used
        if (containsAttr(champ_startAddrsOffset) && containsAttr(champ_endAddrsOffset))
        {
            uint32_t start = static_cast<uint32_t>(_attributeValues.at(static_cast<size_t>(findAttribute(champ_startAddrsOffset))));
            uint32_t end = static_cast<uint32_t>(_attributeValues.at(static_cast<size_t>(findAttribute(champ_endAddrsOffset))));
            if (start == 0 && end == sf2->get(idSmpl, champ_dwLength).dwValue)
            {
                removeAttrAt(findAttribute(champ_startAddrsOffset));
                removeAttrAt(findAttribute(champ_endAddrsOffset));
            }
        }

        // Fixed root key
        if (containsAttr(champ_keynum))
        {
            int indexKeynum = findAttribute(champ_keynum);
            int delta = static_cast<int>(_attributeValues.at(static_cast<size_t>(indexKeynum)) -
                    _attributeValues.at(static_cast<size_t>(findAttribute(champ_overridingRootKey))));

            // Equivalence by using scaleTuning / rootkey / coarse tune
            int scaleIdx = findAttribute(champ_scaleTuning);
            if (scaleIdx != -1)
                _attributeValues[static_cast<size_t>(scaleIdx)] = 0;
            else
            {
                _attributes.push_back(champ_scaleTuning);
                _attributeValues.push_back(0);
            }
            _attributeValues[static_cast<size_t>(findAttribute(champ_overridingRootKey))] =
                    _attributeValues.at(static_cast<size_t>(indexKeynum));
            int coarseIdx = findAttribute(champ_coarseTune);
            if (coarseIdx != -1)
                _attributeValues[static_cast<size_t>(coarseIdx)] += delta;
            else
            {
                _attributes.push_back(champ_coarseTune);
                _attributeValues.push_back(delta);
            }

            removeAttrAt(indexKeynum);
        }

        // Adapt keynum2...
        adaptKeynum2();

        // Adapt LFO
        adaptLfo(sf2, idInst);
    }

    // Merge the two parameter lists
    if (idInst.typeElement == elementInst)
    {
        for (size_t i = 0; i < paramPrst->_attributes.size(); i++)
            merge(paramPrst->_attributes.at(i), paramPrst->_attributeValues.at(i));
    }
    else if (idInst.typeElement == elementInstSmpl)
    {
        // Merge only with existing elements
        for (size_t i = 0; i < paramPrst->_attributes.size(); i++)
            if (containsAttr(paramPrst->_attributes.at(i)))
                merge(paramPrst->_attributes.at(i), paramPrst->_attributeValues.at(i));
    }

    // Merge the modulators
    for (size_t i = 0; i < paramPrst->_modulators.size(); i++)
    {
        // Matching modulator at the instrument level?
        int matchingIndex = -1;
        for (size_t j = 0;  j < this->_modulators.size(); j++)
        {
            if (this->_modulators[j] == paramPrst->_modulators[i])
            {
                matchingIndex = static_cast<int>(j);
                break;
            }
        }
        if (matchingIndex == -1)
        {
            // Only add the modulator for the global division
            if (idInst.typeElement == elementInst)
                this->_modulators.push_back(paramPrst->_modulators[i]);
        }
        else
        {
            // Merge the modulators
            this->_modulators[static_cast<size_t>(matchingIndex)].amount += paramPrst->_modulators[i].amount;
        }
    }

    // Try to remove modLfoToPitch if vib LFO exists
    if (containsAttr(champ_modLfoToPitch) && !containsAttr(champ_vibLfoToPitch))
    {
        int index = findAttribute(champ_modLfoToPitch);
        _attributes.push_back(champ_vibLfoToPitch);
        _attributeValues.push_back(_attributeValues.at(static_cast<size_t>(index)));

        // Copy the parameters
        if (containsAttr(champ_delayModLFO))
        {
            int index2 = findAttribute(champ_delayModLFO);
            int dstIdx = findAttribute(champ_delayVibLFO);
            if (dstIdx != -1)
                _attributeValues[static_cast<size_t>(dstIdx)] = _attributeValues[static_cast<size_t>(index2)];
            else
            {
                _attributes.push_back(champ_delayVibLFO);
                _attributeValues.push_back(_attributeValues[static_cast<size_t>(index2)]);
            }
        }
        if (containsAttr(champ_freqModLFO))
        {
            int index2 = findAttribute(champ_freqModLFO);
            int dstIdx = findAttribute(champ_freqVibLFO);
            if (dstIdx != -1)
                _attributeValues[static_cast<size_t>(dstIdx)] = _attributeValues[static_cast<size_t>(index2)];
            else
            {
                _attributes.push_back(champ_freqVibLFO);
                _attributeValues.push_back(_attributeValues[static_cast<size_t>(index2)]);
            }
        }

        removeAttrAt(index);

        // Completely delete the LFO mod?
        if (!containsAttr(champ_modLfoToVolume) && !containsAttr(champ_modLfoToFilterFc))
        {
            if (containsAttr(champ_delayModLFO))
                removeAttrAt(findAttribute(champ_delayModLFO));
            if (containsAttr(champ_freqModLFO))
                removeAttrAt(findAttribute(champ_freqModLFO));
        }
    }

    // Default values
    if (idInst.typeElement == elementInst)
    {
        const AttributeType defaultValuesToSet[] = {
            champ_attackVolEnv,
            champ_freqModLFO,
            champ_freqVibLFO,
            champ_initialFilterFc,
            champ_sampleModes
        };
        for (AttributeType attributeType : defaultValuesToSet)
        {
            if (!containsAttr(attributeType))
            {
                _attributes.push_back(attributeType);
                _attributeValues.push_back(Attribute::getDefaultRealValue(attributeType, false));
            }
        }
    }

    // Limits
    for (size_t i = 0; i < _attributes.size(); i++)
        _attributeValues[i] = limit(_attributeValues.at(i), _attributes.at(i));

    // Volume correction if modLfoToVolume is on
    double correction = 0;
    idInst.typeElement = elementInst;
    if (containsAttr(champ_modLfoToVolume))
        correction = std::abs(_attributeValues.at(static_cast<size_t>(findAttribute(champ_modLfoToVolume))));
    else if (sf2->isSet(idInst, champ_modLfoToVolume))
        correction = std::abs(static_cast<double>(sf2->get(idInst, champ_modLfoToVolume).shValue) / 10.);
    if (correction != 0)
    {
        int attIdx = findAttribute(champ_initialAttenuation);
        if (attIdx != -1)
            _attributeValues[static_cast<size_t>(attIdx)] += correction;
        else
        {
            _attributes.push_back(champ_initialAttenuation);
            _attributeValues.push_back(correction / DB_SF2_TO_REAL_DB);
        }
    }

    // Modulator velocity => filter cutoff must be ascending
    processDescendingVelocityModulators();

    // Order
    prepend(champ_velRange);
    prepend(champ_keynum);
    prepend(champ_overridingRootKey);
    prepend(champ_keyRange);
}

void SfzParamList::adaptKeynum2()
{
    int minKey = 0, maxKey = 127;
    int keyIdx = findAttribute(champ_keyRange);
    if (keyIdx != -1)
    {
        double keyRange = _attributeValues.at(static_cast<size_t>(keyIdx));
        minKey = static_cast<int>(std::llround(keyRange / 1000));
        maxKey = static_cast<int>(std::llround(keyRange - 1000 * minKey));
    }

    adaptKeynum2(minKey, maxKey, champ_decayModEnv, champ_keynumToModEnvDecay);
    adaptKeynum2(minKey, maxKey, champ_holdModEnv, champ_keynumToModEnvHold);
    adaptKeynum2(minKey, maxKey, champ_decayVolEnv, champ_keynumToVolEnvDecay);
    adaptKeynum2(minKey, maxKey, champ_holdVolEnv, champ_keynumToVolEnvHold);
}

void SfzParamList::adaptKeynum2(int minKey, int maxKey, AttributeType champBase, AttributeType champKeynum)
{
    double valBase = 0.001;
    double valMin, valMax;
    double keyNum;

    int indexKeynum = findAttribute(champKeynum);
    if (indexKeynum != -1)
    {
        keyNum = _attributeValues.at(static_cast<size_t>(indexKeynum));

        int indexValBase = findAttribute(champBase);
        if (indexValBase != -1)
            valBase = _attributeValues.at(static_cast<size_t>(indexValBase));

        valMin = getValKeynum(valBase, minKey, keyNum);
        valMax = getValKeynum(valBase, maxKey, keyNum);
        if (minKey == maxKey)
        {
            if (indexValBase == -1)
            {
                _attributes.push_back(champBase);
                _attributeValues.push_back(valMin);
            }
            else
                _attributeValues[static_cast<size_t>(indexValBase)] = valMin;
            _attributeValues.erase(_attributeValues.begin() + indexKeynum);
            _attributes.erase(_attributes.begin() + indexKeynum);
        }
        else
        {
            keyNum = 127. * (valMin - valMax) / static_cast<double>(minKey - maxKey);
            valBase = (valMax * minKey - valMin * maxKey) / static_cast<double>(minKey - maxKey);
            _attributeValues[static_cast<size_t>(indexKeynum)] = keyNum;
            if (indexValBase == -1)
            {
                _attributes.push_back(champBase);
                _attributeValues.push_back(valBase);
            }
            else
                _attributeValues[static_cast<size_t>(indexValBase)] = valBase;
        }
    }
}

void SfzParamList::adaptLfo(SoundfontManager * sf2, EltID idInstSmpl)
{
    // We are in an instrument division
    EltID idInst = idInstSmpl;
    idInst.typeElement = elementInst;

    auto hasAttr = [this](AttributeType a) { return findAttribute(a) != -1; };

    // Copy the global division parameter values
    if (hasAttr(champ_modLfoToPitch) || hasAttr(champ_modLfoToFilterFc) ||
            hasAttr(champ_modLfoToVolume) || hasAttr(champ_delayModLFO) ||
            hasAttr(champ_freqModLFO))
    {
        if (!hasAttr(champ_delayModLFO) && sf2->isSet(idInst, champ_delayModLFO))
        {
            _attributes.push_back(champ_delayModLFO);
            _attributeValues.push_back(Attribute::toRealValue(champ_delayModLFO, false, sf2->get(idInst, champ_delayModLFO)));
        }
        if (!hasAttr(champ_freqModLFO) && sf2->isSet(idInst, champ_freqModLFO))
        {
            _attributes.push_back(champ_freqModLFO);
            _attributeValues.push_back(Attribute::toRealValue(champ_freqModLFO, false, sf2->get(idInst, champ_freqModLFO)));
        }
        if (!hasAttr(champ_modLfoToPitch) && sf2->isSet(idInst, champ_modLfoToPitch))
        {
            _attributes.push_back(champ_modLfoToPitch);
            _attributeValues.push_back(Attribute::toRealValue(champ_modLfoToPitch, false, sf2->get(idInst, champ_modLfoToPitch)));
        }
        if (!hasAttr(champ_modLfoToFilterFc) && sf2->isSet(idInst, champ_modLfoToFilterFc))
        {
            _attributes.push_back(champ_modLfoToFilterFc);
            _attributeValues.push_back(Attribute::toRealValue(champ_modLfoToFilterFc, false, sf2->get(idInst, champ_modLfoToFilterFc)));
        }
        if (!hasAttr(champ_modLfoToVolume) && sf2->isSet(idInst, champ_modLfoToVolume))
        {
            _attributes.push_back(champ_modLfoToVolume);
            _attributeValues.push_back(Attribute::toRealValue(champ_modLfoToVolume, false, sf2->get(idInst, champ_modLfoToVolume)));
        }
    }
    if (hasAttr(champ_vibLfoToPitch) || hasAttr(champ_delayVibLFO) ||
            hasAttr(champ_freqVibLFO))
    {
        if (!hasAttr(champ_delayVibLFO) && sf2->isSet(idInst, champ_delayVibLFO))
        {
            _attributes.push_back(champ_delayVibLFO);
            _attributeValues.push_back(Attribute::toRealValue(champ_delayVibLFO, false, sf2->get(idInst, champ_delayVibLFO)));
        }
        if (!hasAttr(champ_freqVibLFO) && sf2->isSet(idInst, champ_freqVibLFO))
        {
            _attributes.push_back(champ_freqVibLFO);
            _attributeValues.push_back(Attribute::toRealValue(champ_freqVibLFO, false, sf2->get(idInst, champ_freqVibLFO)));
        }
        if (!hasAttr(champ_vibLfoToPitch) && sf2->isSet(idInst, champ_vibLfoToPitch))
        {
            _attributes.push_back(champ_vibLfoToPitch);
            _attributeValues.push_back(Attribute::toRealValue(champ_vibLfoToPitch, false, sf2->get(idInst, champ_vibLfoToPitch)));
        }
    }
}

double SfzParamList::getValKeynum(double valBase, int key, double keynum)
{
    return valBase * std::pow(2., static_cast<double>(60 - key) * keynum / 1200.);
}

void SfzParamList::prepend(AttributeType attributeType)
{
    int index = findAttribute(attributeType);
    if (index != -1)
    {
        AttributeType chTmp = _attributes.at(static_cast<size_t>(index));
        double value = _attributeValues.at(static_cast<size_t>(index));
        _attributes.erase(_attributes.begin() + index);
        _attributeValues.erase(_attributeValues.begin() + index);
        _attributes.insert(_attributes.begin(), chTmp);
        _attributeValues.insert(_attributeValues.begin(), value);
    }
}

void SfzParamList::loadAttributes(SoundfontManager * sf2, EltID id)
{
    // Load the parameters, do not override existing ones
    bool isPrst = (id.typeElement == elementPrstInstGen || id.typeElement == elementPrstGen);
    EltID parent = id.parent();

    for (int attribute : sf2->getSiblings(id))
    {
        if (findAttribute(static_cast<AttributeType>(attribute)) == -1)
        {
            if (id.typeElement != elementInstGen || (
                        attribute != champ_startAddrsCoarseOffset &&
                        attribute != champ_startAddrsOffset &&
                        attribute != champ_startloopAddrsCoarseOffset &&
                        attribute != champ_startloopAddrsOffset &&
                        attribute != champ_endAddrsCoarseOffset &&
                        attribute != champ_endAddrsOffset &&
                        attribute != champ_endloopAddrsCoarseOffset &&
                        attribute != champ_endloopAddrsOffset &&
                        attribute != champ_keynum &&
                        attribute != champ_keynumToModEnvDecay &&
                        attribute != champ_keynumToModEnvHold &&
                        attribute != champ_keynumToVolEnvDecay &&
                        attribute != champ_keynumToVolEnvHold))
            {
                _attributes.push_back(static_cast<AttributeType>(attribute));
                _attributeValues.push_back(Attribute::toRealValue(static_cast<AttributeType>(attribute), isPrst, sf2->get(parent, static_cast<AttributeType>(attribute))));
            }
        }
    }

    if (id.typeElement == elementInstSmplGen)
    {
        id.typeElement = elementInst;

        // Load pan and attenuation
        getGlobalValue(sf2, id, champ_pan);
        getGlobalValue(sf2, id, champ_initialAttenuation);

        // Load the offsets from the global division
        getGlobalValue(sf2, id, champ_startAddrsCoarseOffset);
        getGlobalValue(sf2, id, champ_startAddrsOffset);
        getGlobalValue(sf2, id, champ_startloopAddrsCoarseOffset);
        getGlobalValue(sf2, id, champ_startloopAddrsOffset);
        getGlobalValue(sf2, id, champ_endAddrsCoarseOffset);
        getGlobalValue(sf2, id, champ_endAddrsOffset);
        getGlobalValue(sf2, id, champ_endloopAddrsCoarseOffset);
        getGlobalValue(sf2, id, champ_endloopAddrsOffset);

        // Load the rootkey from the global division
        getGlobalValue(sf2, id, champ_keynum);

        // Load keynum2... from the global division, with the modulated values
        getGlobalValue(sf2, id, champ_keynumToModEnvDecay);
        if (findAttribute(champ_keynumToModEnvDecay) != -1 &&
            _attributeValues.at(static_cast<size_t>(findAttribute(champ_keynumToModEnvDecay))) != 0)
            getGlobalValue(sf2, id, champ_decayModEnv);
        getGlobalValue(sf2, id, champ_keynumToModEnvHold);
        if (findAttribute(champ_keynumToModEnvHold) != -1 &&
            _attributeValues.at(static_cast<size_t>(findAttribute(champ_keynumToModEnvHold))) != 0)
            getGlobalValue(sf2, id, champ_holdModEnv);
        getGlobalValue(sf2, id, champ_keynumToVolEnvDecay);
        if (findAttribute(champ_keynumToVolEnvDecay) != -1 &&
            _attributeValues.at(static_cast<size_t>(findAttribute(champ_keynumToVolEnvDecay))) != 0)
            getGlobalValue(sf2, id, champ_decayVolEnv);
        getGlobalValue(sf2, id, champ_keynumToVolEnvHold);
        if (findAttribute(champ_keynumToVolEnvHold) != -1 &&
            _attributeValues.at(static_cast<size_t>(findAttribute(champ_keynumToVolEnvHold))) != 0)
            getGlobalValue(sf2, id, champ_holdVolEnv);
    }
}

void SfzParamList::loadModulators(SoundfontManager *sf2, EltID id)
{
    // Load the modulators, do not override existing ones
    for (int i : sf2->getSiblings(id))
    {
        id.indexMod = i;
        ModulatorData modTmp;
        modTmp.srcOper = sf2->get(id, champ_sfModSrcOper).sfModValue;
        modTmp.destOper = sf2->get(id, champ_sfModDestOper).wValue;
        modTmp.amount = sf2->get(id, champ_modAmount).shValue;
        modTmp.amtSrcOper = sf2->get(id, champ_sfModAmtSrcOper).sfModValue;
        modTmp.transOper = sf2->get(id, champ_sfModTransOper).sfTransValue;
        modTmp.index = static_cast<uint16_t>(id.indexMod);

        // Add the modulator in the list
        addModulator(modTmp);
    }

    if (id.typeElement == elementInstMod && sf2->get(EltID(elementSf2, id.indexSf2), champ_customDefaultMods).wValue != 0)
    {
        // Default modulators of the soundfont
        std::vector<ModulatorData> defaultModulators = sf2->getDefaultModulators(id.indexSf2);
        for (ModulatorData &modTmp : defaultModulators)
            addModulator(modTmp);

        // Without any note on velocity to attenuation, the velocity does not change the volume (amp_veltrack=0 instead
        // of 100 by default in the sfz format)
        bool hasVelocityToAttenuation = false;
        for (const ModulatorData &existingModData : _modulators)
            if (!existingModData.srcOper.CC && existingModData.srcOper.Index == GeneralController::GC_noteOnVelocity &&
                !existingModData.amtSrcOper.CC && existingModData.amtSrcOper.Index == GeneralController::GC_noController &&
                existingModData.destOper == champ_initialAttenuation)
                hasVelocityToAttenuation = true;
        if (!hasVelocityToAttenuation)
        {
            ModulatorData modTmp;
            modTmp.srcOper = SFModulator(GeneralController::GC_noteOnVelocity, ModType::typeConcave, true, false);
            modTmp.destOper = champ_initialAttenuation;
            modTmp.amount = 0;
            modTmp.amtSrcOper = SFModulator(GeneralController::GC_noController, ModType::typeLinear, false, false);
            modTmp.transOper = SFTransform::linear;
            addModulator(modTmp);
        }
    }
    else if (id.typeElement == elementInstMod)
    {
        // Add default modulator: note on velocity to attenuation
        ModulatorData modTmp;
        modTmp.srcOper = SFModulator(GeneralController::GC_noteOnVelocity, ModType::typeConcave, true, false);
        modTmp.destOper = champ_initialAttenuation;
        modTmp.amount = 960;
        modTmp.amtSrcOper = SFModulator(GeneralController::GC_noController, ModType::typeLinear, false, false);
        modTmp.transOper = SFTransform::linear;
        addModulator(modTmp);

        // Add default modulator: note on velocity to filter cutoff
        modTmp.srcOper = SFModulator(GeneralController::GC_noteOnVelocity, ModType::typeLinear, true, false);
        modTmp.destOper = champ_initialFilterFc;
        modTmp.amount = -2400;
        modTmp.amtSrcOper = SFModulator(GeneralController::GC_noController, ModType::typeLinear, false, false);
        modTmp.transOper = SFTransform::linear;
        addModulator(modTmp);
    }
}

void SfzParamList::addModulator(ModulatorData &modData)
{
    // Do nothing if a similar modulator is already in the list
    for (const ModulatorData &existingModData : _modulators)
        if (existingModData == modData)
            return;
    _modulators.push_back(modData);
}

void SfzParamList::getGlobalValue(SoundfontManager * sf2, EltID id, AttributeType champ)
{
    // Load a value from the global division
    if (findAttribute(champ) == -1 && sf2->isSet(id, champ))
    {
        _attributes.push_back(champ);
        _attributeValues.push_back(Attribute::toRealValue(champ, false, sf2->get(id, champ)));
    }
}

void SfzParamList::mix(AttributeType champCoarse, AttributeType champFine, int addValue)
{
    int indexCoarse = findAttribute(champCoarse);
    if (indexCoarse != -1)
    {
        int indexFine = findAttribute(champFine);
        if (indexFine != -1)
        {
            _attributeValues[static_cast<size_t>(indexFine)] += _attributeValues[static_cast<size_t>(indexCoarse)];
            _attributes.erase(_attributes.begin() + indexCoarse);
            _attributeValues.erase(_attributeValues.begin() + indexCoarse);
        }
        else
            _attributes[static_cast<size_t>(indexCoarse)] = champFine;
    }

    int indexFine = findAttribute(champFine);
    if (indexFine != -1)
        _attributeValues[static_cast<size_t>(indexFine)] += addValue;
    else
    {
        _attributes.push_back(champFine);
        _attributeValues.push_back(addValue);
    }
}

void SfzParamList::merge(AttributeType attributeType, double value)
{
    int index = findAttribute(attributeType);
    if (index == -1)
    {
        index = static_cast<int>(_attributes.size());
        _attributes.push_back(attributeType);
        _attributeValues.push_back(Attribute::getDefaultRealValue(attributeType, false));
    }

    size_t idx = static_cast<size_t>(index);
    switch (attributeType)
    {
    case champ_fineTune: case champ_coarseTune: case champ_initialAttenuation: case champ_startAddrsOffset:
    case champ_endAddrsOffset: case champ_startloopAddrsOffset: case champ_endloopAddrsOffset:
    case champ_pan: case champ_scaleTuning: case champ_initialFilterQ: case champ_reverbEffectsSend:
    case champ_chorusEffectsSend: case champ_keynumToVolEnvHold: case champ_keynumToVolEnvDecay:
    case champ_sustainVolEnv: case champ_keynumToModEnvHold: case champ_keynumToModEnvDecay:
    case champ_sustainModEnv: case champ_modEnvToPitch: case champ_modEnvToFilterFc: case champ_modLfoToPitch:
    case champ_modLfoToFilterFc: case champ_vibLfoToPitch: case champ_modLfoToVolume:
        _attributeValues[idx] += value;
        break;
    case champ_keynum: case champ_overridingRootKey: case champ_velocity: case champ_exclusiveClass:
    case champ_sampleModes:
        _attributeValues[idx] = value;
        break;
    case champ_initialFilterFc: case champ_delayVolEnv: case champ_attackVolEnv: case champ_holdVolEnv:
    case champ_decayVolEnv: case champ_releaseVolEnv: case champ_delayModEnv: case champ_attackModEnv:
    case champ_holdModEnv: case champ_decayModEnv: case champ_releaseModEnv: case champ_delayModLFO:
    case champ_freqModLFO: case champ_delayVibLFO: case champ_freqVibLFO:
        _attributeValues[idx] *= value;
        break;
    case champ_keyRange: case champ_velRange:{
        int minNew = static_cast<int>(std::llround(value / 1000.));
        int maxNew = static_cast<int>(std::llround(value - 1000. * minNew));
        int minOld = static_cast<int>(std::llround(_attributeValues.at(idx) / 1000.));
        int maxOld = static_cast<int>(std::llround(_attributeValues.at(idx) - 1000. * minOld));
        if (minNew > maxNew)
            std::swap(minNew, maxNew);
        if (minOld > maxOld)
            std::swap(minOld, maxOld);
        if (maxNew < minOld || maxOld < minNew)
        {
            minNew = 0;
            maxNew = 0;
        }
        else
        {
            minNew = std::max(minOld, minNew);
            maxNew = std::min(maxOld, maxNew);
        }
        _attributeValues[idx] = 1000. * minNew + maxNew;
    }break;
    default:
        break;
    }
}

double SfzParamList::limit(double val, AttributeType champ)
{
    // No limits for offsets
    if (champ == champ_startAddrsOffset || champ == champ_endAddrsOffset ||
        champ == champ_startloopAddrsOffset || champ == champ_endloopAddrsOffset)
        return val;

    // Limits applied in method "fromRealValue"
    AttributeValue value = Attribute::fromRealValue(champ, false, val);
    return Attribute::toRealValue(champ, false, value);
}

void SfzParamList::processDescendingVelocityModulators()
{
    for (size_t i = 0; i < _modulators.size(); i++)
    {
        ModulatorData modData = _modulators[i];
        if (!modData.srcOper.CC && modData.srcOper.Index == GeneralController::GC_noteOnVelocity &&
            modData.srcOper.isDescending && !modData.srcOper.isBipolar && modData.srcOper.Type != ModType::typeSwitch &&
            !modData.amtSrcOper.CC && modData.amtSrcOper.Index == GeneralController::GC_noController &&
            modData.transOper == SFTransform::linear)
        {
            if (modData.destOper == champ_initialFilterFc)
            {
                // New filter cutoff
                int attributePos = findAttribute(champ_initialFilterFc);
                if (attributePos == -1)
                    continue;
                _attributeValues[static_cast<size_t>(attributePos)] =
                    getValue(attributePos) * std::pow(2., modData.amount / 1200.);

                // Change the modulator
                modData.srcOper.isDescending = false;
                modData.amount = -modData.amount;
                _modulators[i] = modData;
            }
        }
    }
}
