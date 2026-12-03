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

#include "outputsf.h"
#include "sfindexconverter.h"
#include "soundfontmanager.h"
#include <filesystem>
#include <fstream>
#include "utils.h"
#include "../../input/sf/sf2header.h"
#include "../../input/sf/sf2sdtapart.h"
#include <algorithm>
#include <sstream>
#include "../../input/sf/sf2pdtapart.h"

OutputSf::OutputSf() : AbstractOutput() {}

void OutputSf::processInternal(const std::string &fileName, SoundfontManager * sm, bool &success, std::string &error, int sf2Index, std::map<std::string, OutputOption> & options)
{
    _sm = sm;

    // Get the quality value if a compression of all uncompressed samples is required
    EltID id(elementSf2, sf2Index);
    bool isSf3 = _sm->get(id, champ_IFIL).sfVerValue.wMajor == 3;
    double qualityValue = -1.0;
    if (isSf3 && options.count("quality") > 0)
    {
        int quality = options["quality"].toInt();
        switch (quality)
        {
        case 0: qualityValue = 0.2; break;
        case 2: qualityValue = 1.0; break;
        default: qualityValue = 0.6; break;
        }
    }

    // Check that we don't save over another soundfont already open
    for (int i : _sm->getSiblings(id))
    {
        if (i != sf2Index && _sm->getQstr(EltID(elementSf2, i), champ_filenameInitial) == fileName)
        {
            success = false;
            error = "Please close the file before overriding it.";
            return;
        }
    }

    // Do we override the current file?
    id.indexSf2 = sf2Index;
    if (_sm->getQstr(id, champ_filenameForData) == fileName)
    {
        // Use a temporary file
        std::string filenameTmp = (fileName.size() >= 4 ? fileName.substr(0, fileName.size() - 4) : fileName) + "_tmp";
        std::string extension = isSf3 ? ".sf3" : ".sf2";
        if (std::filesystem::exists(Utils::pathFromUtf8(filenameTmp + extension)))
        {
            int index = 1;
            while (std::filesystem::exists(Utils::pathFromUtf8(filenameTmp + "-" + std::to_string(index) + extension)))
                index++;
            filenameTmp = filenameTmp + "-" + std::to_string(index);
        }
        filenameTmp += extension;

        // Save the file
        this->save(filenameTmp, success, error, sf2Index, qualityValue);
        if (!success)
            return;

        // Delete the initial file
        std::error_code ec;
        if (!std::filesystem::remove(Utils::pathFromUtf8(fileName), ec))
        {
            error = "Cannot delete file \"" + fileName + "\".";
            success = false;
            _sm->clearNewEditing();
            _sm->markAsSaved(sf2Index);
            return;
        }

        // Rename the tmp file
        std::filesystem::rename(Utils::pathFromUtf8(filenameTmp), Utils::pathFromUtf8(fileName), ec);
        if (ec)
        {
            error = "Cannot rename file \"" + filenameTmp + "\".";
            success = false;
            _sm->clearNewEditing();
            _sm->markAsSaved(sf2Index);
            return;
        }

        // Update the source for data
        _sm->set(id, champ_filenameInitial, fileName);
        _sm->set(id, champ_filenameForData, fileName);
        id.typeElement = elementSmpl;
        for (int i : _sm->getSiblings(id))
        {
            id.indexElt = i;
            _sm->set(id, champ_filenameForData, fileName);
        }
    }
    else
    {
        // Just save the file
        this->save(fileName, success, error, sf2Index, qualityValue);
        if (!success)
            return; // Not marked as saved: the changes must not be lost when closing
    }

    _sm->clearNewEditing();
    _sm->markAsSaved(sf2Index);
}

void OutputSf::save(std::string fileName, bool &success, std::string &error, int sf2Index, double qualityValue)
{
    EltID id(elementSf2, sf2Index, 0, 0, 0);
    bool isSf3 = _sm->get(id, champ_IFIL).sfVerValue.wMajor == 3;

    // Update the editing software
    _sm->set(id, champ_ISFT, std::string("a11y_soundfont"));

    // Prepare the data to write
    Sf2Header header;
    Sf2SdtaPart sdtaPart;
    Sf2PdtaPart pdtaPart;
    fillSf2(sf2Index, &header, &sdtaPart, &pdtaPart);

    // Beyond the 16-bit indexes of the format, divisions would get the parameters of other divisions
    error = checkFormatLimits(&pdtaPart);
    if (!error.empty())
    {
        success = false;
        return;
    }

    header.prepareBeforeWritingData(&sdtaPart, &pdtaPart, isSf3, qualityValue);

    // Write everything
    std::ofstream fi(Utils::pathFromUtf8(fileName), std::ios::binary | std::ios::trunc);
    if (!fi.is_open())
    {
        success = false;
        error = "Cannot create file \"" + fileName + "\".";
        return;
    }
    fi << header << sdtaPart << pdtaPart;
    fi.close();

    if (!header._isValid)
    {
        success = false;
        error = "invalid header";
        return;
    }

    if (!sdtaPart._isValid)
    {
        success = false;
        error = "corrupted file (sdta)";
        return;
    }

    if (!pdtaPart._isValid)
    {
        success = false;
        error = "corrupted file (pdta)";
        return;
    }

    // Save fileName
    id.typeElement = elementSf2;
    _sm->set(id, champ_filenameInitial, fileName);
    _sm->set(id, champ_filenameForData, fileName);
    id.typeElement = elementSmpl;
    for (int i : _sm->getSiblings(id))
    {
        id.indexElt = i;
        _sm->set(id, champ_filenameForData, fileName);
    }

    // Sample resolution
    id.typeElement = elementSf2;
    AttributeValue val = _sm->get(id, champ_wBpsSave);
    _sm->set(id, champ_wBpsInit, val);
    id.typeElement = elementSmpl;
    for (int i : _sm->getSiblings(id))
    {
        id.indexElt = i;
        if (_sm->get(id, champ_bpsFile).wValue != val.wValue)
            _sm->set(id, champ_bpsFile, val);
    }

    success = true;
    error = "";
}

void OutputSf::fillSf2(int sf2Index, Sf2Header * header, Sf2SdtaPart * sdtaPart, Sf2PdtaPart * pdtaPart)
{
    EltID id(elementSf2, sf2Index);
    std::string strTmp;
    AttributeValue valTmp;
    uint32_t dwTmp, nGen, nMod;
    std::vector<int> indexes;

    //////////////
    /// HEADER ///
    //////////////

    // Mandatory fields
    header->_versions["ifil"] = _sm->get(id, champ_IFIL).sfVerValue;
    header->_infos["isng"] = _sm->getQstr(id, champ_ISNG).substr(0, 255);
    if (header->_infos["isng"].empty())
        header->_infos["isng"] = "Generic";
    header->_infos["INAM"] = _sm->getQstr(id, champ_name).substr(0, 255);

    // Optional fields
    strTmp = _sm->getQstr(id, champ_IROM);
    if (!strTmp.empty())
        header->_infos["irom"] = strTmp.substr(0, 255);
    valTmp = _sm->get(id, champ_IVER);
    if (valTmp.sfVerValue.wMinor != 0 || valTmp.sfVerValue.wMajor != 0)
        header->_versions["iver"] = valTmp.sfVerValue;
    strTmp = _sm->getQstr(id, champ_ICRD);
    if (!strTmp.empty())
        header->_infos["ICRD"] = strTmp.substr(0, 255);
    strTmp = _sm->getQstr(id, champ_IENG);
    if (!strTmp.empty())
        header->_infos["IENG"] = strTmp.substr(0, 255);
    strTmp = _sm->getQstr(id, champ_IPRD);
    if (!strTmp.empty())
        header->_infos["IPRD"] = strTmp.substr(0, 255);
    strTmp = _sm->getQstr(id, champ_ICOP);
    if (!strTmp.empty())
        header->_infos["ICOP"] = strTmp.substr(0, 255);
    strTmp = _sm->getQstr(id, champ_ICMT);
    if (!strTmp.empty())
    {
        // The comment can be encoded as UTF-8 or Latin1
        header->_infos["ICMT"] = strTmp.substr(0, 65535);
    }
    strTmp = _sm->getQstr(id, champ_ISFT);
    if (!strTmp.empty())
        header->_infos["ISFT"] = strTmp.substr(0, 255);

    // Default modulators of the soundfont, only if it has its own
    if (_sm->get(id, champ_customDefaultMods).wValue != 0)
    {
        EltID idMod(elementSf2Mod, sf2Index);
        std::vector<Sf2PdtaPart_mod> mods(_sm->getSiblings(idMod).size() + 1); // With the terminal record
        dwTmp = 0;
        loadMods(idMod, mods, dwTmp);
        std::ostringstream modStream(std::ios::binary);
        for (size_t i = 0; i < mods.size(); i++)
            modStream << mods[i];
        header->_defaultModulators = modStream.str();
        header->_hasDefaultModulators = true;
    }

    ////////////
    /// SDTA ///
    ////////////

    // Samples
    id.typeElement = elementSmpl;
    indexes = _sm->getSiblings(id);
    for (int i = 0; i < indexes.size(); i++)
    {
        id.indexElt = indexes[i];
        sdtaPart->_sounds.push_back(_sm->getSound(id));
    }
    sdtaPart->_sample24bits = id.indexElt != -1 && _sm->get(EltID(elementSf2, sf2Index), champ_wBpsSave).wValue == 24;

    ////////////
    /// PDTA ///
    ////////////

    SfIndexConverter converterSmpl(EltID(elementSmpl, id.indexSf2));
    SfIndexConverter converterInst(EltID(elementInst, id.indexSf2));

    // Presets
    id.typeElement = elementPrst;
    indexes = _sm->getSiblings(id);
    pdtaPart->_phdrs.resize(indexes.size() + 1);
    dwTmp = 0;
    for (int i = 0; i < indexes.size(); i++)
    {
        id.indexElt = indexes[i];

        // Name
        pdtaPart->_phdrs[i]._name = _sm->getQstr(id, champ_name).substr(0, 20);
        if (pdtaPart->_phdrs[i]._name.empty())
            pdtaPart->_phdrs[i]._name = "preset " + std::to_string(i + 1);

        // Properties
        pdtaPart->_phdrs[i]._preset = _sm->get(id, champ_wPreset).wValue;
        pdtaPart->_phdrs[i]._bank = _sm->get(id, champ_wBank).wValue;
        pdtaPart->_phdrs[i]._library = _sm->get(id, champ_dwLibrary).dwValue;
        pdtaPart->_phdrs[i]._genre = _sm->get(id, champ_dwGenre).dwValue;
        pdtaPart->_phdrs[i]._morphology = _sm->get(id, champ_dwMorphology).dwValue;
        pdtaPart->_phdrs[i]._pBagIndex = dwTmp;

        // Update the bag index (global bag included)
        EltID idChild(elementPrstInst, id.indexSf2, id.indexElt);
        dwTmp += _sm->getSiblings(idChild).size() + 1;
    }
    pdtaPart->_phdrs[indexes.size()]._name = "EOP";
    pdtaPart->_phdrs[indexes.size()]._pBagIndex = dwTmp;

    // Preset bags
    pdtaPart->_pbags.resize(dwTmp + 1);
    dwTmp = 0;
    nGen = 0;
    nMod = 0;
    for (int i = 0; i < indexes.size(); i++)
    {
        id.indexElt = indexes[i];

        // Global division
        pdtaPart->_pbags[dwTmp]._genIndex = nGen;
        pdtaPart->_pbags[dwTmp]._modIndex = nMod;

        // Update the indexes
        EltID idCount(elementPrstGen, id.indexSf2, id.indexElt);
        nGen += _sm->getSiblings(idCount).size();
        idCount.typeElement = elementPrstMod;
        nMod += _sm->getSiblings(idCount).size();
        dwTmp++;

        EltID idChild(elementPrstInst, id.indexSf2, id.indexElt);
        for (int j : _sm->getSiblings(idChild))
        {
            idChild.indexElt2 = j;

            // Instrument division
            pdtaPart->_pbags[dwTmp]._genIndex = nGen;
            pdtaPart->_pbags[dwTmp]._modIndex = nMod;

            // Update the indexes
            EltID idCount(elementPrstInstGen, idChild.indexSf2, idChild.indexElt, idChild.indexElt2);
            nGen += _sm->getSiblings(idCount).size();
            idCount.typeElement = elementPrstInstMod;
            nMod += _sm->getSiblings(idCount).size();
            dwTmp++;
        }
    }
    pdtaPart->_pbags[pdtaPart->_pbags.size() - 1]._genIndex = nGen;
    pdtaPart->_pbags[pdtaPart->_pbags.size() - 1]._modIndex = nMod;

    // Preset mods
    pdtaPart->_pmods.resize(nMod + 1);
    dwTmp = 0;
    for (int i = 0; i < indexes.size(); i++)
    {
        id.indexElt = indexes[i];

        // Global division
        EltID idMod(elementPrstMod, id.indexSf2, id.indexElt);
        loadMods(idMod, pdtaPart->_pmods, dwTmp);

        // Instrument divisions
        EltID idChild(elementPrstInst, id.indexSf2, id.indexElt);
        idMod.typeElement = elementPrstInstMod;
        for (int j : _sm->getSiblings(idChild))
        {
            idMod.indexElt2 = j;
            loadMods(idMod, pdtaPart->_pmods, dwTmp);
        }
    }

    // Preset gens
    pdtaPart->_pgens.resize(nGen + 1);
    dwTmp = 0;
    for (int i = 0; i < indexes.size(); i++)
    {
        id.indexElt = indexes[i];

        // Global division
        EltID idGen(elementPrstGen, id.indexSf2, id.indexElt);
        loadGens(idGen, id, pdtaPart->_pgens, dwTmp, converterInst);

        // Instrument divisions
        EltID idChild(elementPrstInst, id.indexSf2, id.indexElt);
        idGen.typeElement = elementPrstInstGen;
        for (int j : _sm->getSiblings(idChild))
        {
            idChild.indexElt2 = j;
            idGen.indexElt2 = j;
            loadGens(idGen, idChild, pdtaPart->_pgens, dwTmp, converterInst);
        }
    }

    // Instruments
    id.typeElement = elementInst;
    indexes = _sm->getSiblings(id);
    pdtaPart->_insts.resize(indexes.size() + 1);
    dwTmp = 0;
    for (int i = 0; i < indexes.size(); i++)
    {
        id.indexElt = indexes[i];

        // Name
        pdtaPart->_insts[i]._name = _sm->getQstr(id, champ_name).substr(0, 20);
        if (pdtaPart->_insts[i]._name.empty())
            pdtaPart->_insts[i]._name = "instrument " + std::to_string(i + 1);

        // Properties
        pdtaPart->_insts[i]._iBagIndex = dwTmp;

        // Update the bag index (global bag included)
        EltID idChild(elementInstSmpl, id.indexSf2, id.indexElt);
        dwTmp += _sm->getSiblings(idChild).size() + 1;
    }
    pdtaPart->_insts[indexes.size()]._name = "EOI";
    pdtaPart->_insts[indexes.size()]._iBagIndex = dwTmp;

    // Instrument bags
    pdtaPart->_ibags.resize(dwTmp + 1);
    dwTmp = 0;
    nGen = 0;
    nMod = 0;
    for (int i = 0; i < indexes.size(); i++)
    {
        id.indexElt = indexes[i];

        // Global division
        pdtaPart->_ibags[dwTmp]._genIndex = nGen;
        pdtaPart->_ibags[dwTmp]._modIndex = nMod;

        // Update the indexes
        EltID idCount(elementInstGen, id.indexSf2, id.indexElt);
        nGen += _sm->getSiblings(idCount).size();
        idCount.typeElement = elementInstMod;
        nMod += _sm->getSiblings(idCount).size();
        dwTmp++;

        EltID idChild(elementInstSmpl, id.indexSf2, id.indexElt);
        for (int j : _sm->getSiblings(idChild))
        {
            idChild.indexElt2 = j;

            // Instrument division
            pdtaPart->_ibags[dwTmp]._genIndex = nGen;
            pdtaPart->_ibags[dwTmp]._modIndex = nMod;

            // Update the indexes
            EltID idCount(elementInstSmplGen, idChild.indexSf2, idChild.indexElt, idChild.indexElt2);
            nGen += _sm->getSiblings(idCount).size();
            idCount.typeElement = elementInstSmplMod;
            nMod += _sm->getSiblings(idCount).size();
            dwTmp++;
        }
    }
    pdtaPart->_ibags[pdtaPart->_ibags.size() - 1]._genIndex = nGen;
    pdtaPart->_ibags[pdtaPart->_ibags.size() - 1]._modIndex = nMod;

    // Instruments mods
    pdtaPart->_imods.resize(nMod + 1);
    dwTmp = 0;
    for (int i = 0; i < indexes.size(); i++)
    {
        id.indexElt = indexes[i];

        // Global division
        EltID idMod(elementInstMod, id.indexSf2, id.indexElt);
        loadMods(idMod, pdtaPart->_imods, dwTmp);

        // Sample divisions
        EltID idChild(elementInstSmpl, id.indexSf2, id.indexElt);
        idMod.typeElement = elementInstSmplMod;
        for (int j : _sm->getSiblings(idChild))
        {
            idMod.indexElt2 = j;
            loadMods(idMod, pdtaPart->_imods, dwTmp);
        }
    }

    // Instrument gens
    pdtaPart->_igens.resize(nGen + 1);
    dwTmp = 0;
    for (int i = 0; i < indexes.size(); i++)
    {
        id.indexElt = indexes[i];

        // Global division
        EltID idGen(elementInstGen, id.indexSf2, id.indexElt);
        loadGens(idGen, id, pdtaPart->_igens, dwTmp, converterSmpl);

        // Sample divisions
        EltID idChild(elementInstSmpl, id.indexSf2, id.indexElt);
        idGen.typeElement = elementInstSmplGen;
        for (int j : _sm->getSiblings(idChild))
        {
            idChild.indexElt2 = j;
            idGen.indexElt2 = j;
            loadGens(idGen, idChild, pdtaPart->_igens, dwTmp, converterSmpl);
        }
    }

    // Samples
    id.typeElement = elementSmpl;
    indexes = _sm->getSiblings(id);
    pdtaPart->_shdrs.resize(indexes.size() + 1);
    for (int i = 0; i < indexes.size(); i++)
    {
        id.indexElt = indexes[i];

        // Name
        pdtaPart->_shdrs[i]._name = _sm->getQstr(id, champ_name).substr(0, 20);
        if (pdtaPart->_shdrs[i]._name.empty())
            pdtaPart->_shdrs[i]._name = "sample " + std::to_string(i + 1);

        // Properties
        // dwStart, dwEnd, dwStartLoop, dwEndLoop => initiliazed later
        pdtaPart->_shdrs[i]._sampleRate = _sm->get(id, champ_dwSampleRate).dwValue;
        pdtaPart->_shdrs[i]._originalPitch = _sm->get(id, champ_byOriginalPitch).bValue;
        pdtaPart->_shdrs[i]._correction = _sm->get(id, champ_chPitchCorrection).cValue;
        pdtaPart->_shdrs[i]._wSampleLink = converterSmpl.getIndexOf(_sm->get(id, champ_wSampleLink).wValue, false);
        pdtaPart->_shdrs[i]._sfSampleType = _sm->get(id, champ_sfSampleType).sfLinkValue;
    }
    pdtaPart->_shdrs[indexes.size()]._name = "EOS";
}

std::string OutputSf::checkFormatLimits(const Sf2PdtaPart * pdtaPart)
{
    const size_t maxIndex = 0xFFFF;
    std::vector<std::string> exceeded;
    if (pdtaPart->_pbags.size() - 1 > maxIndex)
        exceeded.push_back(std::to_string(pdtaPart->_pbags.size() - 1) + " preset divisions, global divisions included (maximum: " + std::to_string(maxIndex) + ")");
    if (pdtaPart->_pgens.size() - 1 > maxIndex)
        exceeded.push_back(std::to_string(pdtaPart->_pgens.size() - 1) + " preset parameters (maximum: " + std::to_string(maxIndex) + ")");
    if (pdtaPart->_pmods.size() - 1 > maxIndex)
        exceeded.push_back(std::to_string(pdtaPart->_pmods.size() - 1) + " preset modulators (maximum: " + std::to_string(maxIndex) + ")");
    if (pdtaPart->_ibags.size() - 1 > maxIndex)
        exceeded.push_back(std::to_string(pdtaPart->_ibags.size() - 1) + " instrument divisions, global divisions included (maximum: " + std::to_string(maxIndex) + ")");
    if (pdtaPart->_igens.size() - 1 > maxIndex)
        exceeded.push_back(std::to_string(pdtaPart->_igens.size() - 1) + " instrument parameters (maximum: " + std::to_string(maxIndex) + ")");
    if (pdtaPart->_imods.size() - 1 > maxIndex)
        exceeded.push_back(std::to_string(pdtaPart->_imods.size() - 1) + " instrument modulators (maximum: " + std::to_string(maxIndex) + ")");
    if (pdtaPart->_shdrs.size() - 1 > maxIndex + 1)
        exceeded.push_back(std::to_string(pdtaPart->_shdrs.size() - 1) + " samples (maximum: " + std::to_string(maxIndex + 1) + ")");

    if (exceeded.empty())
        return "";
    std::string joined;
    for (size_t i = 0; i < exceeded.size(); ++i)
    {
        if (i > 0)
            joined += ", ";
        joined += exceeded[i];
    }
    return "The soundfont exceeds the limits of the SF2 format: " + joined;
}

void OutputSf::loadMods(EltID idMod, std::vector<Sf2PdtaPart_mod> &mods, uint32_t &index)
{
    SfIndexConverter converterMod2(idMod);
    for (int i : _sm->getSiblings(idMod))
    {
        idMod.indexMod = i;
        mods[index]._sfModSrcOper = _sm->get(idMod, champ_sfModSrcOper).sfModValue;
        mods[index]._sfModDestOper = converterMod2.getIndexOf(_sm->get(idMod, champ_sfModDestOper).wValue, true);
        mods[index]._modAmount = _sm->get(idMod, champ_modAmount).wValue;
        mods[index]._sfModAmtSrcOper = _sm->get(idMod, champ_sfModAmtSrcOper).sfModValue;
        mods[index]._sfModTransOper = _sm->get(idMod, champ_sfModTransOper).wValue;
        index++;
    }
}

void OutputSf::loadGens(EltID idGen, EltID idDiv, std::vector<Sf2PdtaPart_gen> &gens, uint32_t &index, SfIndexConverter &indexConverter)
{
    std::vector<int> attributes = _sm->getSiblings(idGen);

    // First the key range, then the velocity range
    auto moveFront = [&](int attr) { auto it = std::find(attributes.begin(), attributes.end(), attr); if (it != attributes.end()) { attributes.erase(it); attributes.insert(attributes.begin(), attr); } };
    auto moveBack = [&](int attr) { auto it = std::find(attributes.begin(), attributes.end(), attr); if (it != attributes.end()) { attributes.erase(it); attributes.push_back(attr); } };
    moveFront(champ_velRange);
    moveFront(champ_keyRange);

    // At the end the sample or instrument id
    moveBack(champ_sampleID);
    moveBack(champ_instrument);

    for (int attribute : attributes)
    {
        gens[index]._sfGenOper = attribute;
        gens[index]._genAmount =
            (attribute == champ_sampleID || attribute == champ_instrument) ?
                indexConverter.getIndexOf(_sm->get(idDiv, (AttributeType)attribute).wValue, false) :
                _sm->get(idDiv, (AttributeType)attribute).wValue;
        index++;
    }
}

void OutputSf::convertTo16bit(const std::vector<float> &dataSrc, std::vector<uint8_t> &dataDest)
{
    const float * data = dataSrc.data();
    int length = dataSrc.size();

    dataDest.resize(2 * length);
    int16_t * data16 = reinterpret_cast<int16_t *>(dataDest.data());

    for (int i = 0; i < length; i++)
        data16[i] = (Utils::floatToInt24(data[i]) >> 8);
}

void OutputSf::convertTo24bit(const std::vector<float> &dataSrc, std::vector<uint8_t> &dataDest)
{
    const float * data = dataSrc.data();
    int length = dataSrc.size();

    // Get only the last 8 bits of the 24 bits value
    dataDest.resize(length);
    uint8_t * dataChar = dataDest.data();
    for (int i = 0; i < length; i++)
        dataChar[i] = static_cast<uint8_t>(Utils::floatToInt24(data[i]) & 0xFF);
}
