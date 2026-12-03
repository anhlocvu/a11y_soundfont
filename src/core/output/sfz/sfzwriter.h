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

#ifndef SFZWRITER_H
#define SFZWRITER_H

#include <map>
#include <ostream>
#include <string>
#include <vector>

class SfzWriter
{
public:
    SfzWriter(const std::string &filePath);
    ~SfzWriter();

    void newGroup();
    void newRegion();
    void addLine(const std::string &left, const std::string &right = "");
    void addLine(const std::string &left, double value);
    void addLine(const std::string &left, int value);

    bool write();

private:
    class Block
    {
    public:
        Block(const std::string &blockName) : _blockName(blockName) {}
        void addElement(const std::string &left, const std::string &right);
        void removeElement(const std::string &left);
        void write(std::ostream &out);
        std::string getBlockName() { return _blockName; }
        std::map<std::string, std::string> getOpCodes()  { return _opCodes; }

    private:
        void writeTogether(std::ostream &out, const std::string &opCode1, const std::string &opCode2);
        std::string _blockName;
        std::vector<std::string> _lines;
        std::map<std::string, std::string> _opCodes;
        static const std::string SUFFIX_V2;
    };

    void factorizeOpCodes(Block * group, std::vector<Block *> regions);
    void cleanOpCodes(Block * group, std::vector<Block *> regions);
    void cleanOpCodes(Block * group, std::vector<Block *> regions, const std::string &opCodeInGroup, const std::string &opCodeCondition);

    std::string _filePath;
    std::vector<Block *> _blocks;
};

#endif // SFZWRITER_H
