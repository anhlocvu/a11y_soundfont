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

#include "inputparsersfark.h"
#include "abstractextractor.h"
#include "sfarkextractor1.h"
#include "sfarkextractor2.h"
#include "inputfactory.h"
#include "utils.h"
#include <filesystem>

namespace fs = std::filesystem;

InputParserSfArk::InputParserSfArk() : AbstractInputParser() {}

void InputParserSfArk::processInternal(const std::string &fileName, SoundfontManager * sm, bool &success, std::string &error, int &sf2Index, std::string &tempFilePath)
{
    (void)sm;
    success = false;

    std::error_code ec;
    fs::path tmpDir = fs::temp_directory_path(ec);
    std::string baseStem = Utils::pathToUtf8(Utils::pathFromUtf8(fileName).stem());
    std::string tmpPrefix = Utils::pathToUtf8(tmpDir / (baseStem + "_tmp"));

    // Name of the temporary file
    tempFilePath = tmpPrefix;
    if (fs::exists(Utils::pathFromUtf8(tempFilePath + ".sf2"), ec))
    {
        int index = 1;
        while (fs::exists(Utils::pathFromUtf8(tempFilePath + "-" + std::to_string(index) + ".sf2"), ec))
            index++;
        tempFilePath = tempFilePath + "-" + std::to_string(index);
    }
    tempFilePath += ".sf2";

    // Take the right version of the extractor
    AbstractExtractor * sfArkExtractor = nullptr;
    SfArkExtractor1 * extractorV1 = new SfArkExtractor1(fileName.c_str());
    if (extractorV1->isVersion1())
        sfArkExtractor = extractorV1;
    else
    {
        delete extractorV1;
        sfArkExtractor = new SfArkExtractor2(fileName.c_str());
    }

    // Convert data
    if (sfArkExtractor->extract(tempFilePath.c_str()))
    {
        // Then load the sf2
        AbstractInputParser * sf2Input = InputFactory::getInput(tempFilePath);
        sf2Input->process(false);
        if (sf2Input->isSuccess())
        {
            success = true;
            sf2Index = sf2Input->getSf2Index();
        }
        else
            error = sf2Input->getError();
        delete sf2Input;
    }
    else
        error = sfArkExtractor->getError();

    delete sfArkExtractor;
}
