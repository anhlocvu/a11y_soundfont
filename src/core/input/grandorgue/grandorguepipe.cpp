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

#include "grandorguepipe.h"
#include "grandorguedatathrough.h"
#include "soundfontmanager.h"
#include "utils.h"
#include <cmath>
#include <filesystem>

namespace fs = std::filesystem;

GrandOrguePipe::GrandOrguePipe(const std::string &rootDir, GrandOrgueDataThrough * godt) :
    _rootDir(rootDir),
    _godt(godt),
    _relativePath(""),
    _error(""),
    _gain(0),
    _tuning(0)
{
}

void GrandOrguePipe::readData(const std::string &key, const std::string &value)
{
    if (key == "gain")
    {
        if (!GrandOrgueDataThrough::parseDouble(value, _gain))
            _gain = 0;
    }
    else if (key == "amplitudelevel")
    {
        int amplitude = 0;
        if (GrandOrgueDataThrough::parseInt(value, amplitude))
            this->mergeAmplitude(amplitude);
    }
    else if (key == "pitchtuning")
    {
        double fValue = 0.0;
        if (GrandOrgueDataThrough::parseDouble(value, fValue))
        {
            if (fValue < -0.5)
                _tuning = static_cast<int>(fValue - 0.5);
            else if (fValue > 0.5)
                _tuning = static_cast<int>(fValue + 0.5);
            else
                _tuning = 0;
        }
        else
            _tuning = 0;
    }
    else if (key == "#")
    {
        // TODO: read a reference to another pipe such as:
        // Pipe002=REF:001:001:002

        _relativePath = value;
        std::error_code ec;
        if (!fs::exists(Utils::pathFromUtf8(_rootDir + "/" + _relativePath), ec))
            _relativePath.clear();
    }
    else
        _properties[key] = value;
}

void GrandOrguePipe::mergeAmplitude(int amplitude)
{
    // Translate into a gain in dB
    double coef = 0.01 * static_cast<double>(amplitude);
    _gain += 20. * std::log10(coef);
}

bool GrandOrguePipe::isValid()
{
    return !_relativePath.empty() && _error.empty();
}

void GrandOrguePipe::process(EltID parent, int key)
{
    if (!this->isValid())
        return;

    auto applyCommonSettings = [&](EltID idInstSmpl) {
        AttributeValue val;
        // Attenuation
        val.wValue = static_cast<uint16_t>(10. * (_gain - _godt->getMaxGain()) / DB_SF2_TO_REAL_DB + 0.5);
        SoundfontManager::getInstance()->set(idInstSmpl, champ_initialAttenuation, val);

        // Tuning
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
        SoundfontManager::getInstance()->set(idInstSmpl, champ_fineTune, val);
        val.shValue = static_cast<int16_t>(coarseTune);
        SoundfontManager::getInstance()->set(idInstSmpl, champ_coarseTune, val);

        // Rootkey and keyrange
        val.wValue = static_cast<uint16_t>(key);
        SoundfontManager::getInstance()->set(idInstSmpl, champ_overridingRootKey, val);
        val.rValue.byLo = static_cast<uint8_t>(key);
        val.rValue.byHi = static_cast<uint8_t>(key);
        SoundfontManager::getInstance()->set(idInstSmpl, champ_keyRange, val);
    };

    // ATTACK
    std::vector<int> sampleIds = this->getSampleIds(parent.indexSf2, _relativePath);
    SoundfontManager * sm = SoundfontManager::getInstance();
    for (size_t i = 0; i < sampleIds.size(); i++)
    {
        // Create one InstSmpl
        EltID idInstSmpl(elementInstSmpl, parent.indexSf2, parent.indexElt);
        idInstSmpl.indexElt2 = sm->add(idInstSmpl);

        // Link to the sample
        AttributeValue val;
        val.wValue = static_cast<uint16_t>(sampleIds[i]);
        sm->set(idInstSmpl, champ_sampleID, val);

        // Pan
        if (sampleIds.size() == 2)
        {
            val.shValue = (i == 0 ? -500 : 500);
            sm->set(idInstSmpl, champ_pan, val);
        }

        applyCommonSettings(idInstSmpl);

        // Release?
        auto relIt = _properties.find("loadrelease");
        if (relIt != _properties.end() && Utils::toLowerAscii(relIt->second) == "y")
        {
            val.wValue = 3;
            sm->set(idInstSmpl, champ_sampleModes, val);
        }

        // Short release time (0.1s)
        val.shValue = -3980;
        sm->set(idInstSmpl, champ_releaseVolEnv, val);
    }

    // RELEASE
    std::string releaseFilePath = getReleaseFilePath();
    if (!releaseFilePath.empty())
    {
        std::vector<int> relSampleIds = this->getSampleIds(parent.indexSf2, releaseFilePath);
        for (size_t i = 0; i < relSampleIds.size(); i++)
        {
            // Create one InstSmpl
            EltID idInstSmpl(elementInstSmpl, parent.indexSf2, parent.indexElt);
            idInstSmpl.indexElt2 = sm->add(idInstSmpl);

            // Link to the sample
            AttributeValue val;
            val.wValue = static_cast<uint16_t>(relSampleIds[i]);
            sm->set(idInstSmpl, champ_sampleID, val);

            // Pan
            if (relSampleIds.size() == 2)
            {
                val.shValue = (i == 0 ? -500 : 500);
                sm->set(idInstSmpl, champ_pan, val);
            }

            applyCommonSettings(idInstSmpl);

            // Release mode
            val.wValue = 2;
            sm->set(idInstSmpl, champ_sampleModes, val);

            // Short attack time (0.1s)
            val.shValue = -3980;
            sm->set(idInstSmpl, champ_attackVolEnv, val);

            // Long release time
            val.shValue = 8000;
            sm->set(idInstSmpl, champ_releaseVolEnv, val);

            // Possible end offset
            auto endIt = _properties.find("release001releaseend");
            if (endIt != _properties.end())
            {
                uint32_t desiredEnd = 0;
                uint32_t fullLength = sm->get(EltID(elementSmpl, idInstSmpl.indexSf2, relSampleIds[i]), champ_dwLength).dwValue;
                if (GrandOrgueDataThrough::parseUInt32(endIt->second, desiredEnd) && fullLength > desiredEnd)
                {
                    val.shValue = static_cast<int16_t>(-static_cast<int>((fullLength - desiredEnd) % 32768));
                    sm->set(idInstSmpl, champ_endAddrsOffset, val);
                    val.shValue = static_cast<int16_t>(-static_cast<int>((fullLength - desiredEnd) / 32768));
                    sm->set(idInstSmpl, champ_endAddrsCoarseOffset, val);
                }
            }
        }
    }
}

std::vector<int> GrandOrguePipe::getSampleIds(int sf2Id, const std::string &relativeFilePath)
{
    // Samples already loaded?
    std::string filePath = _rootDir + "/" + relativeFilePath;
    std::vector<int> sampleIndex = _godt->getSf2SmplId(filePath);
    if (!sampleIndex.empty())
        return sampleIndex;

    // Otherwise load a new sample
    Sound sound;
    if (!sound.setFileName(filePath, false))
        _error = sound.getError();
    uint32_t nChannels = sound.getUInt32(champ_wChannels);
    std::string name = Utils::pathToUtf8(Utils::pathFromUtf8(filePath).stem());
    if (name.size() < 16)
    {
        // Include the last characters of the relative path with name
        size_t dotPos = relativeFilePath.rfind('.');
        std::string relPath = (dotPos != std::string::npos) ? relativeFilePath.substr(0, dotPos) : relativeFilePath;
        size_t pos = relPath.rfind("./");
        if (pos != std::string::npos)
            relPath = relPath.substr(pos + 2);
        if (relPath.size() > 19)
            name = relPath.substr(relPath.size() - 19);
        else
            name = relPath;
    }
    std::string name2 = name;

    // Possibly adapt the name
    int suffixNumber = 0;
    if (nChannels == 2)
    {
        while ((_godt->sampleNameExists(getName(name, 20, suffixNumber, "L")) ||
                _godt->sampleNameExists(getName(name, 20, suffixNumber, "R"))) &&
               suffixNumber < 100)
        {
            suffixNumber++;
        }
        name2 = getName(name, 20, suffixNumber, "L");
        name = getName(name, 20, suffixNumber, "R");
        _godt->storeSampleName(name);
        _godt->storeSampleName(name2);
    }
    else
    {
        while (_godt->sampleNameExists(getName(name, 20, suffixNumber)) && suffixNumber < 100)
        {
            suffixNumber++;
        }
        name = getName(name, 20, suffixNumber);
        _godt->storeSampleName(name);
    }

    // Create a new sample for each channel
    SoundfontManager * sm = SoundfontManager::getInstance();
    EltID idElt(elementSmpl, sf2Id);
    AttributeValue val;
    bool hasLoop = false;
    for (uint32_t numChannel = 0; numChannel < nChannels; numChannel++)
    {
        idElt.indexElt = sm->add(idElt);
        sampleIndex.push_back(idElt.indexElt);
        if (nChannels == 2)
        {
            if (numChannel == 0)
            {
                // Left
                sm->set(idElt, champ_name, name2);
                val.wValue = static_cast<uint16_t>(idElt.indexElt + 1);
                sm->set(idElt, champ_wSampleLink, val);
                val.sfLinkValue = leftSample;
                sm->set(idElt, champ_sfSampleType, val);
            }
            else
            {
                // Right
                sm->set(idElt, champ_name, name);
                val.wValue = static_cast<uint16_t>(idElt.indexElt - 1);
                sm->set(idElt, champ_wSampleLink, val);
                val.sfLinkValue = rightSample;
                sm->set(idElt, champ_sfSampleType, val);
            }
        }
        else
        {
            sm->set(idElt, champ_name, name);
            val.wValue = 0;
            sm->set(idElt, champ_wSampleLink, val);
            val.sfLinkValue = monoSample;
            sm->set(idElt, champ_sfSampleType, val);
        }
        sm->set(idElt, champ_filenameForData, filePath);
        val.dwValue = sound.getUInt32(champ_dwStart16);
        sm->set(idElt, champ_dwStart16, val);
        val.dwValue = sound.getUInt32(champ_dwStart24);
        sm->set(idElt, champ_dwStart24, val);
        val.wValue = static_cast<uint16_t>(numChannel);
        sm->set(idElt, champ_wChannel, val);
        val.dwValue = sound.getUInt32(champ_dwLength);
        sm->set(idElt, champ_dwLength, val);
        val.dwValue = sound.getUInt32(champ_dwSampleRate);
        sm->set(idElt, champ_dwSampleRate, val);
        val.dwValue = sound.getUInt32(champ_dwStartLoop);
        uint32_t startLoop = val.dwValue;
        sm->set(idElt, champ_dwStartLoop, val);
        val.dwValue = sound.getUInt32(champ_dwEndLoop);
        hasLoop |= (startLoop != val.dwValue);
        sm->set(idElt, champ_dwEndLoop, val);
        val.bValue = static_cast<uint8_t>(sound.getUInt32(champ_byOriginalPitch));
        sm->set(idElt, champ_byOriginalPitch, val);
        val.cValue = static_cast<char>(sound.getInt32(champ_chPitchCorrection));
        sm->set(idElt, champ_chPitchCorrection, val);
    }

    _godt->setSf2SmplId(filePath, sampleIndex, hasLoop);
    return sampleIndex;
}

std::string GrandOrguePipe::getName(const std::string &name, int maxCharacters, int suffixNumber, const std::string &suffix)
{
    int suffixSize = static_cast<int>(suffix.size());

    if (suffixSize > maxCharacters)
        return name.substr(0, static_cast<size_t>(maxCharacters));

    if (suffixNumber == 0)
        return name.substr(0, static_cast<size_t>(maxCharacters - suffixSize)) + suffix;

    std::string suffixNum = std::to_string(suffixNumber);
    int suffixNumSize = static_cast<int>(suffixNum.size()) + 1;

    if (suffixNumSize > 3 || maxCharacters - suffixSize < suffixNumSize)
        return name.substr(0, static_cast<size_t>(maxCharacters - suffixSize)) + suffix;

    return name.substr(0, static_cast<size_t>(maxCharacters - suffixNumSize - suffixSize)) + suffix + "-" + suffixNum;
}

std::string GrandOrguePipe::getReleaseFilePath()
{
    auto it = _properties.find("release001");
    if (it == _properties.end())
        return "";

    std::string relativeFilePath = it->second;
    std::error_code ec;
    if (!fs::exists(Utils::pathFromUtf8(_rootDir + "/" + relativeFilePath), ec))
        return "";

    return relativeFilePath;
}
