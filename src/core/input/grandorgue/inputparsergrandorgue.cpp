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

#include "inputparsergrandorgue.h"
#include "soundfontmanager.h"
#include "grandorguerank.h"
#include "grandorguestop.h"
#include "grandorgueswitch.h"
#include "grandorguedatathrough.h"
#include "utils.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace {

std::string latin1ToUtf8(const std::string &in)
{
    std::string out;
    out.reserve(in.size());
    for (unsigned char c : in)
    {
        if (c < 0x80)
            out.push_back(static_cast<char>(c));
        else
        {
            out.push_back(static_cast<char>(0xC0 | (c >> 6)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        }
    }
    return out;
}

} // namespace

InputParserGrandOrgue::InputParserGrandOrgue() : AbstractInputParser(),
    _currentSection(SECTION_UNKNOWN),
    _currentIndex(-1),
    _godt(new GrandOrgueDataThrough())
{
}

InputParserGrandOrgue::~InputParserGrandOrgue()
{
    for (auto &kv : _ranks)
        delete kv.second;
    _ranks.clear();
    for (auto &kv : _stops)
        delete kv.second;
    _stops.clear();
    for (auto &kv : _switches)
        delete kv.second;
    _switches.clear();
    delete _godt;
}

void InputParserGrandOrgue::processInternal(const std::string &fileName, SoundfontManager * sm, bool &success, std::string &error, int &sf2Index, std::string &tempFilePath)
{
    (void)sm;
    (void)tempFilePath;

    // Initialization
    _currentSection = SECTION_UNKNOWN;
    _currentIndex = -1;
    _ranks.clear();
    _stops.clear();
    _switches.clear();

    // Parse the file
    _rootDir = Utils::pathToUtf8(Utils::pathFromUtf8(fileName).parent_path());
    if (!_rootDir.empty() && (_rootDir.back() == '/' || _rootDir.back() == '\\'))
        _rootDir.pop_back();
    parseFile(fileName, success, error);
    if (!success)
        return;

    // Create a sf2
    createSf2(sf2Index, fileName);
    success = true;
}

void InputParserGrandOrgue::parseFile(const std::string &filename, bool &success, std::string &error)
{
    // Open the file
    std::ifstream inputFile(Utils::pathFromUtf8(filename), std::ios::binary);
    if (!inputFile.is_open())
    {
        success = false;
        error = "Cannot open file \"" + filename + "\"";
        return;
    }

    std::string rawBytes((std::istreambuf_iterator<char>(inputFile)), std::istreambuf_iterator<char>());
    inputFile.close();

    std::string content = Utils::isValidUtf8(rawBytes.data(), rawBytes.size()) ? rawBytes : latin1ToUtf8(rawBytes);
    std::istringstream in(content);
    std::string line;

    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        // Remove comments
        size_t semi = line.find(';');
        if (semi != std::string::npos)
            line = line.substr(0, semi);

        // Trim the line and skip it if empty
        line = Utils::trim(line);
        if (line.empty())
            continue;

        if (line.front() == '[' && line.back() == ']' && line.size() >= 2)
        {
            // New section
            startSection(Utils::toLowerAscii(line.substr(1, line.size() - 2)));
        }
        else
        {
            // Process data
            size_t eqPos = line.find('=');
            if (eqPos == std::string::npos)
                continue;
            std::string key = Utils::toLowerAscii(Utils::trim(line.substr(0, eqPos)));
            std::string value = Utils::trim(line.substr(eqPos + 1));
            std::replace(value.begin(), value.end(), '\\', '/');
            if (!key.empty() && !value.empty())
                processData(key, value);
        }
    }

    success = true;
}

void InputParserGrandOrgue::startSection(const std::string &sectionName)
{
    if (sectionName.rfind("rank", 0) == 0)
    {
        if (!GrandOrgueDataThrough::parseInt(sectionName.substr(4), _currentIndex))
        {
            _currentSection = SECTION_UNKNOWN;
            _currentIndex = -1;
        }
        else
            _currentSection = SECTION_RANK;
    }
    else if (sectionName.rfind("stop", 0) == 0)
    {
        if (!GrandOrgueDataThrough::parseInt(sectionName.substr(4), _currentIndex))
        {
            _currentSection = SECTION_UNKNOWN;
            _currentIndex = -1;
        }
        else
            _currentSection = SECTION_STOP;
    }
    else if (sectionName.rfind("switch", 0) == 0)
    {
        if (!GrandOrgueDataThrough::parseInt(sectionName.substr(6), _currentIndex))
        {
            _currentSection = SECTION_UNKNOWN;
            _currentIndex = -1;
        }
        else
            _currentSection = SECTION_SWITCH;
    }
    else if (sectionName == "organ")
    {
        _currentSection = SECTION_ORGAN;
        _currentIndex = -1;
    }
    else
        _currentSection = SECTION_UNKNOWN;
}

void InputParserGrandOrgue::processData(const std::string &key, const std::string &value)
{
    switch (_currentSection)
    {
    case SECTION_RANK:
        if (_currentIndex != -1)
        {
            if (_ranks.find(_currentIndex) == _ranks.end())
                _ranks[_currentIndex] = new GrandOrgueRank(_rootDir, _godt, _currentIndex);
            _ranks[_currentIndex]->readData(key, value);
        }
        break;
    case SECTION_STOP:
        if (_currentIndex != -1)
        {
            if (_stops.find(_currentIndex) == _stops.end())
                _stops[_currentIndex] = new GrandOrgueStop(_rootDir, _godt, _currentIndex);
            _stops[_currentIndex]->readData(key, value);
        }
        break;
    case SECTION_SWITCH:
        if (_currentIndex != -1)
        {
            if (_switches.find(_currentIndex) == _switches.end())
                _switches[_currentIndex] = new GrandOrgueSwitch(_godt, _currentIndex);
            _switches[_currentIndex]->readData(key, value);
        }
        break;
    case SECTION_ORGAN:
        _organProperties[key] = value;
        break;
    case SECTION_UNKNOWN:
        // Nothing
        break;
    }
}

void InputParserGrandOrgue::createSf2(int &sf2Index, const std::string &filename)
{
    // Create a new soundfont, store the sf2 index
    SoundfontManager * sm = SoundfontManager::getInstance();
    EltID idSf2(elementSf2, -1, -1, -1, -1);
    idSf2.indexSf2 = sm->add(idSf2);
    sf2Index = idSf2.indexSf2;

    // Title, comment
    sm->set(idSf2, champ_name, Utils::pathToUtf8(Utils::pathFromUtf8(filename).stem()));
    sm->set(idSf2, champ_ICMT, this->getComment());

    // Pre-process everything
    for (const auto &kv : _ranks)
        kv.second->preProcess();
    for (const auto &kv : _stops)
        kv.second->preProcess();
    for (const auto &kv : _switches)
        kv.second->preProcess();
    _godt->finalizePreprocess();

    // Process switches and stops for creating presets and instruments
    for (const auto &kv : _switches)
        kv.second->process(sm, sf2Index, _stops, _ranks);
    _godt->useNextBank();
    for (const auto &kv : _stops)
        kv.second->process(sm, sf2Index, _ranks);
}

std::string InputParserGrandOrgue::getComment()
{
    std::string comment;
    auto appendProp = [&](const std::string &key, const std::string &label) {
        auto it = _organProperties.find(key);
        if (it != _organProperties.end())
        {
            if (!comment.empty())
                comment += "\n";
            comment += label + ": " + it->second;
        }
    };
    appendProp("churchname", "Church name");
    appendProp("churchaddress", "Church address");
    appendProp("organbuilder", "Organ builder");
    appendProp("organbuilddate", "Organ build date");
    appendProp("organcomments", "Organ comments");
    appendProp("recordingdetails", "Recording details");
    return comment;
}
