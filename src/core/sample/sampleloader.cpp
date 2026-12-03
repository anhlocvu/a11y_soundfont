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

#include "sampleloader.h"
#include "soundfontmanager.h"
#include "sampletrimming.h"
#include "sound.h"
#include <algorithm>
#include "utils.h"

namespace
{
bool containsCaseInsensitive(const std::vector<std::string> &list, const std::string &target)
{
    const std::string lower = Utils::toLowerAscii(target);
    for (const std::string &item : list)
        if (Utils::toLowerAscii(item) == lower)
            return true;
    return false;
}
} // namespace

SampleLoader::SampleLoader() :
    _sm(SoundfontManager::getInstance()),
    _trimStart(false),
    _trimEnd(false)
{

}

void SampleLoader::setProcessing(bool trimStart, bool trimEnd)
{
    _trimStart = trimStart;
    _trimEnd = trimEnd;
}

// Replace status
// -1: duplicate all
//  0: duplicate
//  1: replace
//  2: replace all
//  3: ignore
//  4: ignore all

IdList SampleLoader::load(std::string path, int numSf2, int *replace)
{
    EltID id(elementSmpl, numSf2);
    IdList loadedSmpl;

    loading(path);
    

    // Get information about a sample
    Sound sound;
    if (!sound.setFileName(path))
    {
        showError(sound.getError());
        return loadedSmpl;
    }
    unsigned int nChannels = sound.getUInt32(champ_wChannels);

    // Add a sample
    SoundfontManager * sm = SoundfontManager::getInstance();
    AttributeValue val;
    const std::string baseFile = Utils::pathFromUtf8(path).filename().u8string();
    const size_t dotPos = baseFile.find('.');
    std::string nom = (dotPos == std::string::npos) ? baseFile : baseFile.substr(0, dotPos);

    // Replacement?
    int indexL = -1;
    int indexR = -1;
    std::string qStr3 = "";
    if (*replace != -1)
    {
        for (int j : sm->getSiblings(id))
        {
            id.indexElt = j;
            if (nChannels == 2)
            {
                if (sm->getQstr(id, champ_name) == (nom.substr(0, 19) + "L"))
                {
                    indexL = j;
                    qStr3 = "Sample \"" + nom.substr(0, 19) + "L\" already exists. Replace?";
                }
                else if (sm->getQstr(id, champ_name) == (nom.substr(0, 19) + "R"))
                {
                    indexR = j;
                    qStr3 = "Sample \"" + nom.substr(0, 19) + "R\" already exists. Replace?";
                }
            }
            else
            {
                if (sm->getQstr(id, champ_name) == nom.substr(0, 20))
                {
                    indexL = j;
                    qStr3 = "Sample \"" + nom.substr(0, 20) + "\" already exists. Replace?";
                }
            }
        }
        if (*replace != 2 && *replace != 4 && (indexL != -1 || indexR != -1))
        {
            // Replacement?
            *replace = askReplacement(qStr3, *replace);
        }
    }

    // Adjust the name, if already used
    if (*replace == 0 || *replace == -1)
    {
        std::vector<std::string> listSampleName;
        for (int j : sm->getSiblings(id))
        {
            id.indexElt = j;
            listSampleName.push_back(sm->getQstr(id, champ_name));
        }

        int suffixNumber = 0;
        if (nChannels == 1)
        {
            while (containsCaseInsensitive(listSampleName, getName(nom, 20, suffixNumber)) && suffixNumber < 100)
            {
                suffixNumber++;
            }
            nom = getName(nom, 20, suffixNumber);
        }
        else
        {
            while ((containsCaseInsensitive(listSampleName, getName(nom, 19, suffixNumber) + "L") ||
                    containsCaseInsensitive(listSampleName, getName(nom, 19, suffixNumber) + "R")) &&
                   suffixNumber < 100)
            {
                suffixNumber++;
            }
            nom = getName(nom, 19, suffixNumber);
        }
    }

    for (unsigned int j = 0; j < nChannels; j++)
    {
        if (*replace < 3 || (nChannels == 2 && j == 0 && indexL == -1) ||
                (nChannels == 2 && j == 1 && indexR == -1) ||
                (nChannels == 1 && indexL == -1)) // Don't ignore
        {
            if (((nChannels == 2 && j == 0 && indexL != -1) ||
                 (nChannels == 2 && j == 1 && indexR != -1) ||
                 (nChannels == 1 && indexL != -1)) && (*replace == 2 || *replace == 1))
            {
                if ((nChannels == 2 && j == 0 && indexL != -1) || (nChannels == 1 && indexL != -1))
                    id.indexElt = indexL;
                else
                    id.indexElt = indexR;

                // Update data
                val.wValue = static_cast<uint16_t>(j);
                sound.set(champ_wChannel, val);
                sm->setData(id, sound.getDataFloat(true));
            }
            else
            {
                // Add a sample
                id.indexElt = sm->add(id);
                if (nChannels == 2)
                {
                    if (j == 0)
                    {
                        // Left
                        sm->set(id, champ_name, nom.substr(0, 19) + "L");
                        val.wValue = static_cast<uint16_t>(id.indexElt) + 1;
                        sm->set(id, champ_wSampleLink, val);
                        val.sfLinkValue = leftSample;
                        sm->set(id, champ_sfSampleType, val);
                    }
                    else
                    {
                        // Right
                        sm->set(id, champ_name, nom.substr(0, 19) + "R");
                        val.wValue = static_cast<uint16_t>(id.indexElt) - 1;
                        sm->set(id, champ_wSampleLink, val);
                        val.sfLinkValue = rightSample;
                        sm->set(id, champ_sfSampleType, val);
                    }
                }
                else
                {
                    sm->set(id, champ_name, nom.substr(0, 20));
                    val.wValue = 0;
                    sm->set(id, champ_wSampleLink, val);
                    val.sfLinkValue = monoSample;
                    sm->set(id, champ_sfSampleType, val);
                }
                sm->set(id, champ_filenameForData, path);
                val.dwValue = sound.getUInt32(champ_dwStart16);
                sm->set(id, champ_dwStart16, val);
                val.dwValue = sound.getUInt32(champ_dwStart24);
                sm->set(id, champ_dwStart24, val);
            }

            loadedSmpl.push_back(id);

            // Configuration du sample
            val.wValue = static_cast<uint16_t>(j);
            sm->set(id, champ_wChannel, val);
            val.dwValue = sound.getUInt32(champ_dwLength);
            sm->set(id, champ_dwLength, val);
            val.dwValue = sound.getUInt32(champ_dwSampleRate);
            sm->set(id, champ_dwSampleRate, val);
            val.dwValue = sound.getUInt32(champ_dwStartLoop);
            sm->set(id, champ_dwStartLoop, val);
            val.dwValue = sound.getUInt32(champ_dwEndLoop);
            sm->set(id, champ_dwEndLoop, val);
            val.bValue = static_cast<uint8_t>(sound.getUInt32(champ_byOriginalPitch));
            sm->set(id, champ_byOriginalPitch, val);
            val.cValue = static_cast<char>(sound.getInt32(champ_chPitchCorrection));
            sm->set(id, champ_chPitchCorrection, val);
        }
    }

    // Automatically remove the blank at the end and at the start? (the noise before the sound is a reference for the
    // end)
    if (_trimEnd)
        SampleTrimming::trimEnd(_sm, loadedSmpl);
    if (_trimStart)
        SampleTrimming::trimStart(_sm, loadedSmpl);

    return loadedSmpl;
}

std::string SampleLoader::getName(std::string name, int maxCharacters, int suffixNumber)
{
    if (suffixNumber == 0)
        return name.substr(0, static_cast<size_t>(maxCharacters));
    std::string suffix = std::to_string(suffixNumber);
    int suffixSize = suffix.size();
    if (suffixSize > 3 || maxCharacters < suffixSize + 1)
        return name.substr(0, static_cast<size_t>(maxCharacters));
    return name.substr(0, static_cast<size_t>(maxCharacters - suffixSize - 1)) + "-" + suffix;
}
