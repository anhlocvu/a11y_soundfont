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

#include "csvfileinstprst.h"
#include "soundfontmanager.h"
#include "soundfonts.h"
#include "soundfont.h"
#include "instprst.h"
#include "division.h"
#include <sstream>

CsvFileInstPrst::CsvFileInstPrst(const std::string &filePath, bool isPrst, bool rawValues) : AbstractCsvFile(filePath),
    _isPrst(isPrst),
    _rawValues(rawValues),
    _globalAttributes(nullptr),
    _attributes(nullptr),
    _globalAttributesSet(nullptr),
    _attributesSet(nullptr)
{}

std::vector<std::string> CsvFileInstPrst::getHeaders()
{
    std::vector<std::string> headers = {
        "id",
        _isPrst ? "instrument id" : "sample id",
        "key range",
        "velocity range",
        "attenuation",
        "pan"
    };
    if (!_isPrst)
    {
        headers.push_back("loop playback");
        headers.push_back("root key");
    }
    const char * commonCols[] = {
        "coarse tuning",
        "fine tuning",
        "scale tuning",
        "filter cutoff",
        "filter resonance",
        "vol env delay",
        "vol env attack",
        "vol env hold",
        "vol env decay",
        "vol env sustain",
        "vol env release",
        "key -> vol env hold",
        "key -> vol env decay",
        "mod env delay",
        "mod env attack",
        "mod env hold",
        "mod env decay",
        "mod env sustain",
        "mod env release",
        "mod env -> pitch",
        "mod env -> filter",
        "key -> mod env hold",
        "key -> mod env decay",
        "mod LFO delay",
        "mod LFO freq",
        "mod LFO -> pitch",
        "mod LFO -> filter",
        "mod LFO -> volume",
        "vib LFO delay",
        "vib LFO freq",
        "vib LFO -> pitch"
    };
    for (const char * col : commonCols)
        headers.push_back(col);
    if (!_isPrst)
        headers.push_back("exclusive class");
    headers.push_back("chorus");
    headers.push_back("reverb");
    if (!_isPrst)
    {
        const char * instTail[] = {
            "fixed key",
            "fixed velocity",
            "sample start offset",
            "sample start coarse offset",
            "sample end offset",
            "sample end coarse offset",
            "loop start offset",
            "loop start coarse offset",
            "loop end offset",
            "loop end coarse offset"
        };
        for (const char * col : instTail)
            headers.push_back(col);
    }

    return headers;
}

bool CsvFileInstPrst::write(SoundfontManager * sm, EltID idElt)
{
    // Global division
    InstPrst * elt = _isPrst ?
        sm->getSoundfonts()->getSoundfont(idElt.indexSf2)->getPreset(idElt.indexElt) :
        sm->getSoundfonts()->getSoundfont(idElt.indexSf2)->getInstrument(idElt.indexElt);
    Division * globalDiv = elt->getGlobalDivision();
    _globalAttributes = globalDiv->getAttributeValues();
    _globalAttributesSet = globalDiv->getAttributeSet();

    // Browse all divisions linked to a sample or an instrument
    for (Division * div : elt->getDivisions().values())
    {
        if (div->isHidden())
            continue;
        _attributes = div->getAttributeValues();
        _attributesSet = div->getAttributeSet();

        std::vector<std::string> elements;
        elements.push_back(std::to_string(div->getId().indexElt2));
        elements.push_back(std::to_string((_isPrst ? _attributes[champ_instrument] : _attributes[champ_sampleID]).wValue));

        elements.push_back(getRValue(champ_keyRange));
        elements.push_back(getRValue(champ_velRange));
        elements.push_back(getShValue(champ_initialAttenuation));
        elements.push_back(getShValue(champ_pan));

        if (!_isPrst)
        {
            AttributeValue * val = getAttributeValue(champ_sampleModes);
            switch (val->wValue)
            {
            case 0: elements.push_back("no loop"); break;
            case 1: elements.push_back("loop"); break;
            case 2: elements.push_back("end only"); break;
            case 3: elements.push_back("loop + end"); break;
            default: elements.push_back(std::to_string(val->wValue)); break;
            }

            elements.push_back(getShValue(champ_overridingRootKey));
        }

        elements.push_back(getShValue(champ_coarseTune));
        elements.push_back(getShValue(champ_fineTune));
        elements.push_back(getShValue(champ_scaleTuning));
        elements.push_back(getShValue(champ_initialFilterFc));
        elements.push_back(getShValue(champ_initialFilterQ));

        elements.push_back(getShValue(champ_delayVolEnv));
        elements.push_back(getShValue(champ_attackVolEnv));
        elements.push_back(getShValue(champ_holdVolEnv));
        elements.push_back(getShValue(champ_decayVolEnv));
        elements.push_back(getShValue(champ_sustainVolEnv));
        elements.push_back(getShValue(champ_releaseVolEnv));
        elements.push_back(getShValue(champ_keynumToVolEnvHold));
        elements.push_back(getShValue(champ_keynumToVolEnvDecay));

        elements.push_back(getShValue(champ_delayModEnv));
        elements.push_back(getShValue(champ_attackModEnv));
        elements.push_back(getShValue(champ_holdModEnv));
        elements.push_back(getShValue(champ_decayModEnv));
        elements.push_back(getShValue(champ_sustainModEnv));
        elements.push_back(getShValue(champ_releaseModEnv));
        elements.push_back(getShValue(champ_modEnvToPitch));
        elements.push_back(getShValue(champ_modEnvToFilterFc));
        elements.push_back(getShValue(champ_keynumToModEnvHold));
        elements.push_back(getShValue(champ_keynumToModEnvDecay));

        elements.push_back(getShValue(champ_delayModLFO));
        elements.push_back(getShValue(champ_freqModLFO));
        elements.push_back(getShValue(champ_modLfoToPitch));
        elements.push_back(getShValue(champ_modLfoToFilterFc));
        elements.push_back(getShValue(champ_modLfoToVolume));

        elements.push_back(getShValue(champ_delayVibLFO));
        elements.push_back(getShValue(champ_freqVibLFO));
        elements.push_back(getShValue(champ_vibLfoToPitch));

        if (!_isPrst)
            elements.push_back(getWValue(champ_exclusiveClass));

        elements.push_back(getShValue(champ_chorusEffectsSend));
        elements.push_back(getShValue(champ_reverbEffectsSend));

        if (!_isPrst)
        {
            elements.push_back(getShValue(champ_keynum));
            elements.push_back(getShValue(champ_velocity));

            elements.push_back(getShValue(champ_startAddrsOffset));
            elements.push_back(getShValue(champ_startAddrsCoarseOffset));
            elements.push_back(getShValue(champ_endAddrsOffset));
            elements.push_back(getShValue(champ_endAddrsCoarseOffset));

            elements.push_back(getShValue(champ_startloopAddrsOffset));
            elements.push_back(getShValue(champ_startloopAddrsCoarseOffset));
            elements.push_back(getShValue(champ_endloopAddrsOffset));
            elements.push_back(getShValue(champ_endloopAddrsCoarseOffset));
        }

        if (!this->writeLine(elements))
            return false;
    }

    return true;
}

std::string CsvFileInstPrst::getRValue(AttributeType type)
{
    AttributeValue * value = getAttributeValue(type);
    return std::to_string(value->rValue.byLo) + "-" + std::to_string(value->rValue.byHi);
}

std::string CsvFileInstPrst::getShValue(AttributeType type)
{
    AttributeValue * value = getAttributeValue(type);
    if (_rawValues)
        return std::to_string(value->shValue);
    std::ostringstream oss;
    oss << Attribute::toRealValue(type, _isPrst, *value);
    return oss.str();
}

std::string CsvFileInstPrst::getWValue(AttributeType type)
{
    AttributeValue * value = getAttributeValue(type);
    if (_rawValues)
        return std::to_string(value->wValue);
    std::ostringstream oss;
    oss << Attribute::toRealValue(type, _isPrst, *value);
    return oss.str();
}

AttributeValue * CsvFileInstPrst::getAttributeValue(AttributeType type)
{
    if (_attributesSet[type])
        return &_attributes[type];

    if (_globalAttributesSet[type])
        return &_globalAttributes[type];

    _defaultValue = Attribute::getDefaultStoredValue(type, _isPrst);
    return &_defaultValue;
}
