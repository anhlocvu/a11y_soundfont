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

#include "inputparserdls.h"
#include <filesystem>
#include <fstream>
#include "soundfontmanager.h"
#include "soundfontmanagerbuilder.h"
#include "sf2filesource.h"
#include "dlsreader.h"
#include "utils.h"

InputParserDls::InputParserDls() : AbstractInputParser() {}

void InputParserDls::processInternal(const std::string &fileName, SoundfontManager * sm, bool &success, std::string &error, int &sf2Index, std::string &tempFilePath)
{
    (void)tempFilePath;

    const std::filesystem::path filePath = Utils::pathFromUtf8(fileName);
    if (!std::filesystem::exists(filePath))
    {
        success = false;
        error = "Cannot find file \"" + fileName + "\".";
        return;
    }

    std::ifstream file(filePath, std::ios::binary | std::ios::ate);
    if (!file.is_open())
    {
        success = false;
        error = "Access denied for reading file \"" + fileName + "\".";
        return;
    }

    const uint64_t fileLen = static_cast<uint64_t>(file.tellg());
    file.seekg(0, std::ios::beg);
    Sf2FileSource source(file, fileLen);
    SoundfontManagerBuilder builder(sm, -1);
    DlsReader reader;
    success = reader.read(source, fileName, builder);
    file.close();
    if (success)
        sf2Index = builder.getSf2Index();
    else
        error = "This is not a DLS file.";
}
