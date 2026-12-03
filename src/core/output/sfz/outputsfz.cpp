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

#include "outputsfz.h"
#include "soundfontmanager.h"
#include "conversion_sfz.h"
#include "utils.h"
#include <filesystem>

OutputSfz::OutputSfz() : AbstractOutput() {}

void OutputSfz::processInternal(const std::string &fileNameIn, SoundfontManager * sm, bool &success, std::string &error, int sf2Index, std::map<std::string, OutputOption> & options)
{
    (void)sm;

    std::string fileName = fileNameIn;
    // Directory (possibly remove the extension .sfz)
    if (fileName.size() >= 4 && Utils::toLowerAscii(fileName.substr(fileName.size() - 4)) == ".sfz")
    {
        std::filesystem::path p = Utils::pathFromUtf8(fileName);
        fileName = Utils::pathToUtf8(p.parent_path() / p.stem());
    }

    // Options
    bool presetPrefix = options.count("prefix") ? options["prefix"].toBool() : false;
    bool bankDir = options.count("bankdir") ? options["bankdir"].toBool() : false;
    bool gmSort = options.count("gmsort") ? options["gmsort"].toBool() : false;

    // Convert
    error = ConversionSfz().convert(fileName, EltID(elementSf2, sf2Index), presetPrefix, bankDir, gmSort);
    success = error.empty();
}
