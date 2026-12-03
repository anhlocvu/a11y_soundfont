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

#include "outputcsv.h"
#include "soundfontmanager.h"
#include "csv/csvfilesamples.h"
#include "csv/csvfileinstprst.h"
#include "utils.h"
#include <filesystem>
#include <iomanip>
#include <sstream>

namespace fs = std::filesystem;

namespace {

std::string pad3(int val)
{
    std::ostringstream oss;
    oss << std::setw(3) << std::setfill('0') << val;
    return oss.str();
}

} // namespace

OutputCsv::OutputCsv() : AbstractOutput() {}

void OutputCsv::processInternal(const std::string &fileNameIn, SoundfontManager * sm, bool &success, std::string &error, int sf2Index, std::map<std::string, OutputOption> & options)
{
    bool rawValues = false;
    auto optIt = options.find("raw_values");
    if (optIt != options.end())
        rawValues = optIt->second.toBool();

    std::string fileName = fileNameIn;

    // Create the base directory (possibly remove the extension .csv first)
    if (fileName.size() >= 4 && Utils::toLowerAscii(fileName.substr(fileName.size() - 4)) == ".csv")
    {
        fs::path p = Utils::pathFromUtf8(fileName);
        fileName = Utils::pathToUtf8(p.parent_path() / p.stem());
    }
    std::error_code ec;
    if (fs::exists(Utils::pathFromUtf8(fileName), ec))
    {
        int i = 1;
        while (fs::exists(Utils::pathFromUtf8(fileName + "-" + std::to_string(i)), ec))
            i++;
        fileName += "-" + std::to_string(i);
    }
    if (!fs::create_directories(Utils::pathFromUtf8(fileName), ec))
    {
        success = false;
        error = "cannot create directory \"" + fileName + "\"";
        return;
    }

    // Sample data
    CsvFileSamples csvSamples(fileName + "/samples.csv");
    if (!csvSamples.writeSamples(sm, EltID(elementSmpl, sf2Index)))
    {
        error = csvSamples.getError();
        success = false;
        return;
    }

    // Instrument data
    EltID instId(elementInst, sf2Index);
    for (int instNumber : sm->getSiblings(instId))
    {
        instId.indexElt = instNumber;

        // Name of the file
        std::string name = Utils::removeForbiddenFilePathCharacters(sm->getQstr(instId, champ_name));

        CsvFileInstPrst csvInstrument(
            fileName + "/instrument " + pad3(instNumber) + " " + name + ".csv",
            false, rawValues);
        if (!csvInstrument.write(sm, instId))
        {
            error = csvInstrument.getError();
            success = false;
            return;
        }
    }

    // Preset data
    EltID prstId(elementPrst, sf2Index);
    for (int prstNumber : sm->getSiblings(prstId))
    {
        prstId.indexElt = prstNumber;

        // Name of the file
        std::string name = Utils::removeForbiddenFilePathCharacters(sm->getQstr(prstId, champ_name));

        // Bank / preset
        uint16_t bank = sm->get(prstId, champ_wBank).wValue;
        uint16_t preset = sm->get(prstId, champ_wPreset).wValue;

        CsvFileInstPrst csvPreset(
            fileName + "/preset " + pad3(bank) + "_" + pad3(preset) + " " + name + ".csv",
            true, rawValues);
        if (!csvPreset.write(sm, prstId))
        {
            error = csvPreset.getError();
            success = false;
            return;
        }
    }

    // Nothing special
    success = true;
    error.clear();
}
