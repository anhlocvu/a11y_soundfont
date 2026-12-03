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

#include "csvfilesamples.h"
#include "soundfontmanager.h"
#include "soundfonts.h"
#include "soundfont.h"
#include "smpl.h"
#include <algorithm>

CsvFileSamples::CsvFileSamples(const std::string &filePath) : AbstractCsvFile(filePath) {}

std::vector<std::string> CsvFileSamples::getHeaders()
{
    return {
        "id",
        "name",
        "sample type",
        "sample link id",
        "pitch",
        "pitch correction (cents)",
        "length",
        "start loop",
        "end loop",
        "sample rate",
        "bits per sample"
    };
}

bool CsvFileSamples::writeSamples(SoundfontManager * sm, EltID idSf2)
{
    for (Smpl * elt : sm->getSoundfonts()->getSoundfont(idSf2.indexSf2)->getSamples().values())
    {
        if (elt->isHidden())
            continue;

        std::vector<std::string> elements;
        elements.push_back(std::to_string(elt->getId().indexElt));
        std::string name = elt->getName();
        std::replace(name.begin(), name.end(), ',', '_');
        elements.push_back(name);
        switch (elt->_sfSampleType)
        {
        case linkInvalid: elements.push_back("invalid"); break;
        case monoSample: elements.push_back("mono"); break;
        case rightSample: elements.push_back("right"); break;
        case leftSample: elements.push_back("left"); break;
        case linkedSample: elements.push_back("linked"); break;
        case RomMonoSample: elements.push_back("mono (ROM)"); break;
        case RomRightSample: elements.push_back("right (ROM)"); break;
        case RomLeftSample: elements.push_back("left (ROM)"); break;
        case RomLinkedSample: elements.push_back("linked (ROM)"); break;
        default:
            elements.push_back(std::to_string(static_cast<int>(elt->_sfSampleType)));
            break;
        }
        elements.push_back(std::to_string(elt->_wSampleLink));
        elements.push_back(std::to_string(elt->_sound.getUInt32(champ_byOriginalPitch)));
        elements.push_back(std::to_string(elt->_sound.getInt32(champ_chPitchCorrection)));
        elements.push_back(std::to_string(elt->_sound.getUInt32(champ_dwLength)));
        elements.push_back(std::to_string(elt->_sound.getUInt32(champ_dwStartLoop)));
        elements.push_back(std::to_string(elt->_sound.getUInt32(champ_dwEndLoop)));
        elements.push_back(std::to_string(elt->_sound.getUInt32(champ_dwSampleRate)));
        elements.push_back(std::to_string(elt->_sound.getUInt32(champ_bpsFile)));

        if (!this->writeLine(elements))
            return false;
    }

    return true;
}
