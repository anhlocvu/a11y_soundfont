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

#include "sfzwriter.h"
#include "utils.h"
#include <fstream>
#include <sstream>

const std::string SfzWriter::Block::SUFFIX_V2 = " // sfz v2";

SfzWriter::SfzWriter(const std::string &filePath) :
    _filePath(filePath)
{
    _blocks.push_back(new Block(""));
}

SfzWriter::~SfzWriter()
{
    for (Block * block : _blocks)
        delete block;
    _blocks.clear();
}

void SfzWriter::newGroup()
{
    _blocks.push_back(new Block("group"));
}

void SfzWriter::newRegion()
{
    _blocks.push_back(new Block("region"));
}

void SfzWriter::addLine(const std::string &left, const std::string &right)
{
    _blocks.back()->addElement(left, right);
}

void SfzWriter::addLine(const std::string &left, double value)
{
    std::ostringstream oss;
    oss << value;
    addLine(left, oss.str());
}

void SfzWriter::addLine(const std::string &left, int value)
{
    addLine(left, std::to_string(value));
}

bool SfzWriter::write()
{
    std::ofstream sfzFile(Utils::pathFromUtf8(_filePath), std::ios::binary | std::ios::trunc);
    if (!sfzFile.is_open())
        return false;

    // Process opCodes
    Block * currentGroup = nullptr;
    std::vector<Block *> currentRegions;
    for (size_t i = 0; i <= _blocks.size(); i++)
    {
        if (i == _blocks.size() || _blocks[i]->getBlockName() == "group")
        {
            if (currentGroup != nullptr && !currentRegions.empty())
            {
                // Factorize the regions inside the group
                factorizeOpCodes(currentGroup, currentRegions);

                // Delete parameters if they are needed in no regions
                cleanOpCodes(currentGroup, currentRegions);
            }

            // A new group is open
            if (i < _blocks.size())
            {
                currentGroup = _blocks[i];
                currentRegions.clear();
            }
        }
        else
            currentRegions.push_back(_blocks[i]);
    }

    for (Block * block : _blocks)
        block->write(sfzFile);

    return sfzFile.good();
}

void SfzWriter::factorizeOpCodes(Block * group, std::vector<Block *> regions)
{
    if (regions.size() < 2)
        return;

    // All parameter defined in the first region (taking into account the default parameters)
    std::map<std::string, std::string> sameParameters = regions[0]->getOpCodes();
    std::map<std::string, std::string> defaultParameters = group->getOpCodes();
    for (const auto &kv : defaultParameters)
        if (sameParameters.find(kv.first) == sameParameters.end())
            sameParameters[kv.first] = kv.second;

    // Then compare with all other regions (still taking into account the default parameters)
    for (size_t i = 1; i < regions.size(); i++)
    {
        std::map<std::string, std::string> otherParameters = regions[i]->getOpCodes();
        for (const auto &kv : defaultParameters)
            if (otherParameters.find(kv.first) == otherParameters.end())
                otherParameters[kv.first] = kv.second;

        for (auto it = sameParameters.begin(); it != sameParameters.end(); )
        {
            auto otherIt = otherParameters.find(it->first);
            if (otherIt == otherParameters.end() || otherIt->second != it->second)
                it = sameParameters.erase(it);
            else
                ++it;
        }
    }

    // For all parameters that are the same across all regions, define the value in the group only
    for (const auto &kv : sameParameters)
    {
        for (Block * block : regions)
            block->removeElement(kv.first);

        // Detect default values (they don't need to be written)
        bool isDefault = false;
        if (kv.first == "pan" || kv.first == "tune" || kv.first == "volume")
            isDefault = (kv.second == "0");

        if (!isDefault)
            group->addElement(kv.first, kv.second);
    }
}

void SfzWriter::cleanOpCodes(Block * group, std::vector<Block *> regions)
{
    cleanOpCodes(group, regions, "amplfo_freq", "amplfo_depth");
    cleanOpCodes(group, regions, "fillfo_freq", "fillfo_depth");
    cleanOpCodes(group, regions, "pitchlfo_freq", "pitchlfo_depth");
}

void SfzWriter::cleanOpCodes(Block * group, std::vector<Block *> regions, const std::string &opCodeInGroup, const std::string &opCodeCondition)
{
    auto groupOps = group->getOpCodes();
    if (groupOps.find(opCodeInGroup) != groupOps.end() && groupOps.find(opCodeCondition) == groupOps.end())
    {
        bool withDepth = false;
        for (Block * block : regions)
        {
            auto ops = block->getOpCodes();
            if (ops.find(opCodeCondition) != ops.end())
            {
                withDepth = true;
                break;
            }
        }
        if (!withDepth)
            group->removeElement(opCodeInGroup);
    }
}

void SfzWriter::Block::addElement(const std::string &left, const std::string &right)
{
    if (right.empty())
        _lines.push_back(left);
    else
        _opCodes[left] = right;
}

void SfzWriter::Block::removeElement(const std::string &left)
{
    _opCodes.erase(left);
}

void SfzWriter::Block::write(std::ostream &out)
{
    if (!_blockName.empty())
    {
        out << "\n<" << _blockName << ">";
        auto it = _opCodes.find("sample");
        if (it != _opCodes.end())
        {
            out << " sample=" << it->second;
            _opCodes.erase(it);
        }
        out << "\n";
    }

    // Some opcodes can be written together
    writeTogether(out, "lochan", "hichan");
    writeTogether(out, "lokey", "hikey");
    writeTogether(out, "lovel", "hivel");
    for (const std::string &line : _lines)
        out << line << "\n";
    for (const auto &kv : _opCodes)
    {
        out << kv.first << "=" << kv.second;
        if (kv.first.size() >= 5 && kv.first.compare(kv.first.size() - 5, 5, "cc133") == 0)
            out << SUFFIX_V2;
        out << "\n";
    }
}

void SfzWriter::Block::writeTogether(std::ostream &out, const std::string &opCode1, const std::string &opCode2)
{
    auto it1 = _opCodes.find(opCode1);
    auto it2 = _opCodes.find(opCode2);
    if (it1 == _opCodes.end() || it2 == _opCodes.end())
        return;

    out << opCode1 << "=" << it1->second << " "
        << opCode2 << "=" << it2->second << "\n";
    _opCodes.erase(opCode1);
    _opCodes.erase(opCode2);
}
