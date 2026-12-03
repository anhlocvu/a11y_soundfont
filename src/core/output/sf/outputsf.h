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

#ifndef OUTPUTSF_H
#define OUTPUTSF_H

#include "abstractoutput.h"
#include "basetypes.h"
#include "../../input/sf/sf2pdtapart_mod.h"
#include "../../input/sf/sf2pdtapart_gen.h"
#include "sfindexconverter.h"
class SoundfontManager;
class Sf2Header;
class Sf2SdtaPart;
class Sf2PdtaPart;

class OutputSf : public AbstractOutput
{
    
public:
    OutputSf();

protected:
    void processInternal(const std::string &fileName, SoundfontManager * sm, bool &success, std::string &error, int sf2Index, std::map<std::string, OutputOption> & options) override;

private:
    SoundfontManager * _sm;

    void save(std::string fileName, bool &success, std::string &error, int sf2Index, double qualityValue);
    void fillSf2(int sf2Index, Sf2Header * header, Sf2SdtaPart * sdtaPart, Sf2PdtaPart * pdtaPart);
    std::string checkFormatLimits(const Sf2PdtaPart * pdtaPart);
    void loadMods(EltID idMod, std::vector<Sf2PdtaPart_mod> &mods, uint32_t &index);
    void loadGens(EltID idGen, EltID idDiv, std::vector<Sf2PdtaPart_gen> &gens, uint32_t &index, SfIndexConverter &indexConverter);
    static void convertTo16bit(const std::vector<float> &dataSrc, std::vector<uint8_t> &dataDest);
    static void convertTo24bit(const std::vector<float> &dataSrc, std::vector<uint8_t> &dataDest);
};

#endif // OUTPUTSF_H
