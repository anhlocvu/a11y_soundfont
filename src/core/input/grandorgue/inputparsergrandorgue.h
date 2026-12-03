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

#ifndef INPUTPARSERGRANDORGUE_H
#define INPUTPARSERGRANDORGUE_H

#include "abstractinputparser.h"
#include <map>
#include <string>

class GrandOrgueRank;
class GrandOrgueStop;
class GrandOrgueSwitch;
class GrandOrgueDataThrough;
class SoundfontManager;

class InputParserGrandOrgue : public AbstractInputParser
{
public:
    InputParserGrandOrgue();
    ~InputParserGrandOrgue() override;
    bool canFastLoad() override { return true; }

protected:
    void processInternal(const std::string &fileName, SoundfontManager * sm, bool &success, std::string &error, int &sf2Index, std::string &tempFilePath) override;

private:
    enum Section
    {
        SECTION_UNKNOWN,
        SECTION_STOP,
        SECTION_ORGAN,
        SECTION_RANK,
        SECTION_SWITCH
    };

    void parseFile(const std::string &filename, bool &success, std::string &error);
    void startSection(const std::string &sectionName);
    void processData(const std::string &key, const std::string &value);
    void createSf2(int &sf2Index, const std::string &filename);
    std::string getComment();

    std::string _rootDir;
    Section _currentSection;
    int _currentIndex; // Of a rank or stop, -1 if unknown
    GrandOrgueDataThrough * _godt;
    std::map<int, GrandOrgueRank*> _ranks; // Pipes are included in ranks...
    std::map<int, GrandOrgueStop*> _stops; // ...that are included in stops... (but pipes can be directly included in stops)
    std::map<int, GrandOrgueSwitch*> _switches; // ...that are triggered by switches (but stops can also be triggered without switches)
    std::map<std::string, std::string> _organProperties;
};

#endif // INPUTPARSERGRANDORGUE_H
