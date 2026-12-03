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

#ifndef GRANDORGUEDATATHROUGH_H
#define GRANDORGUEDATATHROUGH_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>

class GrandOrgueDataThrough
{
public:
    GrandOrgueDataThrough();

    // Gain per rank (instrument)
    void setMaxRankGain(int rankId, double gain);
    double getMaxRankGain(int rankId);

    // Finalize the pre-process
    void finalizePreprocess();

    // Maximum gain found in the sample set
    double getMaxGain() { return _maxGain; }

    // Match between a sample name and a sample index / loop mode (stereo samples have 2 ids)
    void setSf2SmplId(const std::string &filePath, const std::vector<int> &sf2ElementIds, bool hasLoop);
    std::vector<int> getSf2SmplId(const std::string &filePath);
    bool hasLoop(const std::string &filePath);

    // Store all created sample name and check if a name already exists
    void storeSampleName(const std::string &sampleName);
    bool sampleNameExists(const std::string &sampleName);

    void useNextBank();
    void getNextBankPreset(int &bank, int &preset);

    // Shared parsing helpers for GrandOrgue .organ INI properties
    static bool parseInt(const std::string &text, int &out);
    static bool parseUInt32(const std::string &text, uint32_t &out);
    static bool parseDouble(const std::string &text, double &out);

private:
    std::map<int, double> _maxGainPerRank;
    double _maxGain;
    std::map<std::string, std::vector<int> > _smplIds;
    std::map<std::string, bool> _hasLoop;
    std::vector<std::string> _sampleNames;
    int _currentBank;
    int _currentPreset;
};

#endif // GRANDORGUEDATATHROUGH_H
