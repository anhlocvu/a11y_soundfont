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

#ifndef CONVERSION_SFZ_H
#define CONVERSION_SFZ_H

#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "basetypes.h"
#include "sfz/sfzwriter.h"
class SfzParamList;
class SoundfontManager;
class BalanceParameters;
class SfzWriter;

class ConversionSfz
{
public:
    ConversionSfz();

    /// Convert a soundfont
    /// dirPath is the root directory and must be created yet (otherwise a suffix will be added)
    std::string convert(const std::string &dirPath, EltID idSf2, bool presetPrefix, bool bankDir, bool gmSort);

private:
    SoundfontManager * _sf2;
    std::map<int, std::pair<int, std::string> > _mapSamples;
    std::map<int, int> _stereoIds;
    std::string _dirSamples;
    bool _bankSortEnabled, _gmSortEnabled;
    SfzWriter * _sfzWriter;

    void exportPrst(const std::string &dir, EltID id, bool presetPrefix);
    std::string getPathSfz(const std::string &dir, const std::string &name);
    std::string getSamplePath(EltID idSmpl, int &sampleChannel, int &linkedSampleId);
    std::map<AttributeType, AttributeValue> getInstSmplParameters(EltID idInstSmpl);

    int findOtherChannel(EltID idSmpl);
    void writeEntete(EltID id);
    void writeGroup(SfzParamList * listeParam, bool isPercKit);
    void writeRegion(SfzParamList * listeParam, const std::string &pathSample, BalanceParameters *balance);
    void writeElement(AttributeType champ, double value);
    void writeModulator(ModulatorData modData);
    bool isIncluded(SfzParamList * paramPrst, EltID idInstSmpl);
    static double dbToPercent(double dB) { return 100. * std::pow(10, -dB / 20); }
    static int lastLettersToRemove(const std::string &str1, const std::string &str2);
    static std::string getDirectoryName(int numPreset);
    static std::string getDrumCategory(int numPreset);
};

#endif // CONVERSION_SFZ_H
