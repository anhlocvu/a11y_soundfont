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

#include "conversion_sfz.h"
#include "soundfontmanager.h"
#include "sampleutils.h"
#include "samplewriterwav.h"
#include "attribute.h"
#include "sfzparamlist.h"
#include "balanceparameters.h"
#include "sfzwriter.h"
#include "utils.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <sstream>

namespace fs = std::filesystem;

namespace {

int roundToInt(double v)
{
    return static_cast<int>(std::llround(v));
}

std::string pad3Digits(int v)
{
    std::ostringstream oss;
    oss << std::setw(3) << std::setfill('0') << v;
    return oss.str();
}

std::string replaceNewlinesWithSpace(std::string s)
{
    for (char &c : s)
    {
        if (c == '\r' || c == '\n')
            c = ' ';
    }
    return s;
}

std::string currentDateYmd()
{
    std::time_t now = std::time(nullptr);
    std::tm tmNow {};
#ifdef _WIN32
    localtime_s(&tmNow, &now);
#else
    localtime_r(&now, &tmNow);
#endif
    char buf[16] {};
    std::strftime(buf, sizeof(buf), "%Y/%m/%d", &tmNow);
    return std::string(buf);
}

bool createDirIfNeeded(const std::string &path)
{
    std::error_code ec;
    fs::path p = Utils::pathFromUtf8(path);
    if (fs::exists(p, ec))
        return fs::is_directory(p, ec);
    return fs::create_directories(p, ec);
}

} // namespace

ConversionSfz::ConversionSfz() :
    _sf2(SoundfontManager::getInstance()),
    _bankSortEnabled(false),
    _gmSortEnabled(false),
    _sfzWriter(nullptr)
{}

std::string ConversionSfz::convert(const std::string &dirPathIn, EltID idSf2, bool presetPrefix, bool bankDir, bool gmSort)
{
    std::string dirPath = dirPathIn;
    std::error_code ec;

    // Create the base directory
    if (fs::exists(Utils::pathFromUtf8(dirPath), ec))
    {
        int i = 1;
        while (fs::exists(Utils::pathFromUtf8(dirPath + "-" + std::to_string(i)), ec))
            i++;
        dirPath += "-" + std::to_string(i);
    }
    if (!fs::create_directories(Utils::pathFromUtf8(dirPath), ec))
        return "cannot create directory \"" + dirPath + "\"";

    // More than one bank in use?
    int uniqueBankNumber = -1;
    _bankSortEnabled = false;
    EltID presetId(elementPrst, idSf2.indexSf2);
    for (int presetNumber : _sf2->getSiblings(presetId))
    {
        presetId.indexElt = presetNumber;
        if (uniqueBankNumber == -1)
            uniqueBankNumber = _sf2->get(presetId, champ_wBank).wValue;
        else if (uniqueBankNumber != _sf2->get(presetId, champ_wBank).wValue)
        {
            _bankSortEnabled = true;
            uniqueBankNumber = -1;
            break;
        }
    }

    _bankSortEnabled &= bankDir;
    _gmSortEnabled = gmSort;

    // Sample directory
    _dirSamples = dirPath + "/samples";
    createDirIfNeeded(_dirSamples);

    // For each preset in the soundfont
    for (int presetNumber : _sf2->getSiblings(presetId))
    {
        presetId.indexElt = presetNumber;

        // Directory that will contain the sfz file
        std::string sourceDir = dirPath;

        int numBank = _sf2->get(presetId, champ_wBank).wValue;
        int numPreset = _sf2->get(presetId, champ_wPreset).wValue;

        if (_bankSortEnabled)
        {
            sourceDir += "/" + pad3Digits(numBank);
            createDirIfNeeded(sourceDir);
        }
        if (_gmSortEnabled)
        {
            if (numBank == 128)
            {
                if (_bankSortEnabled || uniqueBankNumber == 128)
                    sourceDir += "/" + getDrumCategory(numPreset);
                else
                    sourceDir += "/" + getDirectoryName(128);
            }
            else
                sourceDir += "/" + getDirectoryName(numPreset);
            createDirIfNeeded(sourceDir);
        }

        exportPrst(sourceDir, presetId, presetPrefix);
    }

    return "";
}

void ConversionSfz::exportPrst(const std::string &dir, EltID id, bool presetPrefix)
{
    std::string numText;
    if (presetPrefix)
        numText = pad3Digits(_sf2->get(id, champ_wPreset).wValue) + "_";
    int numBank = _sf2->get(id, champ_wBank).wValue;

    _sfzWriter = new SfzWriter(getPathSfz(dir, numText + _sf2->getQstr(id, champ_name)) + ".sfz");
    writeEntete(id);
    id.typeElement = elementPrstInst;
    for (int i : _sf2->getSiblings(id))
    {
        id.indexElt2 = i;
        std::vector<EltID> listProcessedInstSmpl;

        // Preset parameters
        SfzParamList * paramPrst = new SfzParamList(_sf2, id);

        // ID of the linked instrument
        EltID idInst = EltID(elementInst, id.indexSf2, _sf2->get(id, champ_instrument).wValue);

        // Instrument parameters
        SfzParamList * paramInst = new SfzParamList(_sf2, paramPrst, idInst);
        writeGroup(paramInst, numBank == 128);

        // Write each division of the instrument, ordered by keyRange.byLo
        std::vector<EltID> listInstSmpl;
        {
            EltID idInstSmpl(elementInstSmpl, idInst.indexSf2, idInst.indexElt);
            std::multimap<int, EltID> map;
            for (int j : _sf2->getSiblings(idInstSmpl))
            {
                idInstSmpl.indexElt2 = j;
                map.emplace(_sf2->get(idInstSmpl, champ_keyRange).rValue.byLo, idInstSmpl);
            }
            listInstSmpl.reserve(map.size());
            for (const auto &kv : map)
                listInstSmpl.push_back(kv.second);
        }

        for (size_t j = 0; j < listInstSmpl.size(); j++)
        {
            // Already processed or not covered by the preset range?
            EltID idInstSmpl = listInstSmpl.at(j);
            if (std::find(listProcessedInstSmpl.begin(), listProcessedInstSmpl.end(), idInstSmpl) != listProcessedInstSmpl.end() ||
                !isIncluded(paramPrst, idInstSmpl))
                continue;

            // Get the sample path
            int sampleChannel = 0, linkedSampleId = -1;
            std::string samplePath = getSamplePath(EltID(elementSmpl, idInstSmpl.indexSf2, _sf2->get(idInstSmpl, champ_sampleID).wValue),
                                               sampleChannel, linkedSampleId);

            // Balance parameters
            BalanceParameters balance(sampleChannel == 0);
            balance.storeAttenuationAndPan(_sf2, idInstSmpl, sampleChannel, paramInst, paramPrst);

            // If the sample is stereo, search another instSmpl that exactly matches the other channel
            if (sampleChannel != 0)
            {
                // Parameters of the current InstSmpl
                std::map<AttributeType, AttributeValue> map = getInstSmplParameters(idInstSmpl);

                int index = -1;
                for (size_t k = j + 1; k < listInstSmpl.size(); k++)
                {
                    if (_sf2->get(listInstSmpl.at(k), champ_sampleID).wValue != linkedSampleId)
                        continue;

                    // Parameters of the other InstSmpl
                    std::map<AttributeType, AttributeValue> mapLinked = getInstSmplParameters(listInstSmpl.at(k));

                    // Compare parameters
                    if (map.size() == mapLinked.size())
                    {
                        bool isEqual = true;
                        for (const auto &kv : map)
                        {
                            AttributeType attribute = kv.first;
                            if (attribute != champ_sampleID)
                            {
                                auto it = mapLinked.find(attribute);
                                if (it == mapLinked.end() || it->second.shValue != kv.second.shValue)
                                {
                                    isEqual = false;
                                    break;
                                }
                            }
                        }
                        if (!isEqual)
                            continue;
                    }
                    else
                        continue;

                    index = static_cast<int>(k);
                    break;
                }

                if (index != -1)
                {
                    listProcessedInstSmpl.push_back(listInstSmpl[static_cast<size_t>(index)]);
                    balance.storeAttenuationAndPan(_sf2, listInstSmpl[static_cast<size_t>(index)], -sampleChannel, paramInst, paramPrst);
                }
            }

            balance.computeSfzParameters();
            SfzParamList * paramInstSmpl = new SfzParamList(_sf2, paramPrst, idInstSmpl);
            writeRegion(paramInstSmpl, samplePath, &balance);
            delete paramInstSmpl;
            listProcessedInstSmpl.push_back(idInstSmpl);
        }
        delete paramInst;
        delete paramPrst;
    }

    _sfzWriter->write();

    // Delete the writer so that a new one can be created for the next preset
    delete _sfzWriter;
    _sfzWriter = nullptr;
}

std::string ConversionSfz::getPathSfz(const std::string &dir, const std::string &nameIn)
{
    std::string name = nameIn;
    std::replace(name.begin(), name.end(), '.', ' ');
    name = Utils::trim(name);
    if (name.empty())
        name = "untitled";
    name = Utils::removeForbiddenFilePathCharacters(name);

    std::error_code ec;
    auto existsAny = [&](const std::string &candidate) {
        return fs::exists(Utils::pathFromUtf8(dir + "/" + candidate + ".sfz"), ec) ||
               fs::exists(Utils::pathFromUtf8(dir + "/" + candidate), ec);
    };

    if (existsAny(name))
    {
        int i = 1;
        while (existsAny(name + "-" + std::to_string(i)))
            i++;
        name = name + "-" + std::to_string(i);
    }

    return dir + "/" + name;
}

std::map<AttributeType, AttributeValue> ConversionSfz::getInstSmplParameters(EltID idInstSmpl)
{
    EltID idInstSmplGen(elementInstSmplGen, idInstSmpl.indexSf2, idInstSmpl.indexElt, idInstSmpl.indexElt2);
    std::map<AttributeType, AttributeValue> map;
    for (int champ : _sf2->getSiblings(idInstSmplGen))
    {
        if (champ == champ_pan || champ == champ_initialAttenuation)
            continue; // Skip these attributes
        map[static_cast<AttributeType>(champ)] = _sf2->get(idInstSmpl, static_cast<AttributeType>(champ));
    }
    return map;
}

void ConversionSfz::writeEntete(EltID id)
{
    // Write header
    id.typeElement = elementSf2;
    _sfzWriter->addLine("// Sfz exported from a sf2 file with a11y_soundfont");
    _sfzWriter->addLine("// Name      : " + replaceNewlinesWithSpace(_sf2->getQstr(id, champ_name)));
    _sfzWriter->addLine("// Author    : " + replaceNewlinesWithSpace(_sf2->getQstr(id, champ_IENG)));
    _sfzWriter->addLine("// Copyright : " + replaceNewlinesWithSpace(_sf2->getQstr(id, champ_ICOP)));
    _sfzWriter->addLine("// Date      : " + currentDateYmd());
    _sfzWriter->addLine("// Comment   : " + replaceNewlinesWithSpace(_sf2->getQstr(id, champ_ICMT)));
}

void ConversionSfz::writeGroup(SfzParamList * listeParam, bool isPercKit)
{
    // Write the parameters in common for different regions
    _sfzWriter->newGroup();
    if (isPercKit)
    {
        _sfzWriter->addLine("lochan", 10);
        _sfzWriter->addLine("hichan", 10);
    }
    for (int i = 0; i < listeParam->attributeCount(); i++)
    {
        if (listeParam->getAttribute(i) != champ_pan && listeParam->getAttribute(i) != champ_initialAttenuation)
            writeElement(listeParam->getAttribute(i), listeParam->getValue(i));
    }

    // Associated modulators
    for (int i = 0; i < listeParam->modulatorCount(); i++)
        writeModulator(listeParam->getModulator(i));
}

void ConversionSfz::writeRegion(SfzParamList * listeParam, const std::string &pathSampleIn, BalanceParameters *balance)
{
    // Write the parameters specific to a region
    _sfzWriter->newRegion();
    std::string pathSample = pathSampleIn;
    std::replace(pathSample.begin(), pathSample.end(), '/', '\\');
    _sfzWriter->addLine("sample", pathSample);
    if (!balance->isMono() && balance->getWidth() != 100)
    {
        _sfzWriter->addLine("width", balance->getWidth());
        if (balance->getPosition() != 0)
            _sfzWriter->addLine("position", balance->getPosition());
    }

    // Sample pan and attenuation
    _sfzWriter->addLine("volume", balance->getVolume());
    _sfzWriter->addLine("pan", balance->getPan());

    for (int i = 0; i < listeParam->attributeCount(); i++)
    {
        if (listeParam->getAttribute(i) == champ_initialAttenuation || listeParam->getAttribute(i) == champ_pan)
            continue; // Already processed with the balance
        writeElement(listeParam->getAttribute(i), listeParam->getValue(i));
    }

    // Write the modulators
    for (int i = 0; i < listeParam->modulatorCount(); i++)
        writeModulator(listeParam->getModulator(i));
}

void ConversionSfz::writeElement(AttributeType champ, double value)
{
    switch (champ)
    {
    case champ_fineTune:                _sfzWriter->addLine("tune", roundToInt(value));                    break;
    case champ_coarseTune:              _sfzWriter->addLine("transpose", roundToInt(value));               break;
    case champ_scaleTuning:             _sfzWriter->addLine("pitch_keytrack", roundToInt(value));          break;
    case champ_startloopAddrsOffset:    _sfzWriter->addLine("loop_start", roundToInt(value));              break;
    case champ_startAddrsOffset:        _sfzWriter->addLine("offset", roundToInt(value));                  break;
    case champ_endloopAddrsOffset:      _sfzWriter->addLine("loop_end", roundToInt(value) - 1);            break;
    case champ_endAddrsOffset:          _sfzWriter->addLine("end", roundToInt(value) - 1);                 break;
    case champ_pan:                     _sfzWriter->addLine("pan", 2 * value);                             break;
    case champ_initialAttenuation:      _sfzWriter->addLine("volume", -value * DB_SF2_TO_REAL_DB);         break;
    case champ_initialFilterQ:          _sfzWriter->addLine("resonance", value);                           break;
    case champ_sustainModEnv:
        _sfzWriter->addLine("fileg_sustain", 100. - value);
        _sfzWriter->addLine("pitcheg_sustain", 100. - value);
        break;
    case champ_delayModEnv:
        _sfzWriter->addLine("pitcheg_delay", value);
        _sfzWriter->addLine("fileg_delay", value);
        break;
    case champ_attackModEnv:
        _sfzWriter->addLine("pitcheg_attack", value);
        _sfzWriter->addLine("fileg_attack", value);
        break;
    case champ_holdModEnv:
        _sfzWriter->addLine("pitcheg_hold", value);
        _sfzWriter->addLine("fileg_hold", value);
        break;
    case champ_decayModEnv:
        _sfzWriter->addLine("pitcheg_decay", value);
        _sfzWriter->addLine("fileg_decay", value);
        break;
    case champ_releaseModEnv:
        _sfzWriter->addLine("pitcheg_release", value);
        _sfzWriter->addLine("fileg_release", value);
        break;
    case champ_modEnvToPitch:           _sfzWriter->addLine("pitcheg_depth", roundToInt(value));           break;
    case champ_modEnvToFilterFc:        _sfzWriter->addLine("fileg_depth", roundToInt(value));             break;
    case champ_keynumToModEnvHold:
        _sfzWriter->addLine("pitcheg_holdcc133", value);
        _sfzWriter->addLine("fileg_holdcc133", value);
        break;
    case champ_keynumToModEnvDecay:
        _sfzWriter->addLine("pitcheg_decaycc133", value);
        _sfzWriter->addLine("fileg_decaycc133", value);
        break;
    case champ_delayModLFO:
        _sfzWriter->addLine("amplfo_delay", value);
        _sfzWriter->addLine("fillfo_delay", value);
        break;
    case champ_freqModLFO:
        _sfzWriter->addLine("amplfo_freq", value);
        _sfzWriter->addLine("fillfo_freq", value);
        break;
    case champ_modLfoToVolume:          _sfzWriter->addLine("amplfo_depth", value);                        break;
    case champ_modLfoToFilterFc:        _sfzWriter->addLine("fillfo_depth", value);                        break;
    case champ_modLfoToPitch:           /* IMPOSSIBLE !!! */                                               break;
    case champ_keynum:
        _sfzWriter->addLine("pitch_keycenter", std::to_string(roundToInt(value)));
        _sfzWriter->addLine("pitch_keytrack", 0);
        break;
    case champ_reverbEffectsSend:       _sfzWriter->addLine("effect1", value);                             break;
    case champ_chorusEffectsSend:       _sfzWriter->addLine("effect2", value);                             break;
    case champ_delayVolEnv:             _sfzWriter->addLine("ampeg_delay", value);                         break;
    case champ_attackVolEnv:            _sfzWriter->addLine("ampeg_attack", value);                        break;
    case champ_sustainVolEnv:           _sfzWriter->addLine("ampeg_sustain", dbToPercent(value));          break;
    case champ_holdVolEnv:              _sfzWriter->addLine("ampeg_hold", value);                          break;
    case champ_decayVolEnv:             _sfzWriter->addLine("ampeg_decay", value);                         break;
    case champ_keynumToVolEnvHold:      _sfzWriter->addLine("ampeg_holdcc133", value);                     break;
    case champ_keynumToVolEnvDecay:     _sfzWriter->addLine("ampeg_decaycc133", value);                    break;
    case champ_releaseVolEnv:           _sfzWriter->addLine("ampeg_release", value);                       break;
    case champ_overridingRootKey:
        _sfzWriter->addLine("pitch_keycenter", std::to_string(roundToInt(value)));
        break;
    case champ_delayVibLFO:             _sfzWriter->addLine("pitchlfo_delay", value);                      break;
    case champ_freqVibLFO:              _sfzWriter->addLine("pitchlfo_freq", value);                       break;
    case champ_vibLfoToPitch:           _sfzWriter->addLine("pitchlfo_depth", roundToInt(value));          break;
    case champ_velocity:
        _sfzWriter->addLine("amp_velcurve_1", value / 127.);
        _sfzWriter->addLine("amp_velcurve_127", value / 127.);
        break;
    case champ_exclusiveClass:
        if (value != 0)
        {
            _sfzWriter->addLine("group", roundToInt(value));
            _sfzWriter->addLine("off_by", roundToInt(value));
        }
        break;
    case champ_initialFilterFc:
        _sfzWriter->addLine("fil_type", "lpf_2p");
        _sfzWriter->addLine("cutoff", roundToInt(value));
        break;
    case champ_keyRange:{
        int lokey = roundToInt(value / 1000.);
        int hikey = roundToInt(value - 1000. * roundToInt(value / 1000.));
        if (lokey > hikey)
            std::swap(lokey, hikey);
        if (lokey != hikey)
        {
            _sfzWriter->addLine("lokey", std::to_string(lokey));
            _sfzWriter->addLine("hikey", std::to_string(hikey));
        }
        else
            _sfzWriter->addLine("key", std::to_string(lokey));
    }break;
    case champ_velRange:{
        int lovel = roundToInt(value / 1000.);
        int hivel = roundToInt(value - 1000. * lovel);
        if (lovel > hivel)
            std::swap(lovel, hivel);
        _sfzWriter->addLine("lovel", lovel);
        _sfzWriter->addLine("hivel", hivel);
    }break;
    case champ_sampleModes:
        if (value == 0.)
            _sfzWriter->addLine("loop_mode", "no_loop");
        else if (value == 1.)
            _sfzWriter->addLine("loop_mode", "loop_continuous");
        else if (value == 2.)
        {
            _sfzWriter->addLine("loop_mode", "one_shot");
            _sfzWriter->addLine("trigger", "release");
        }
        else if (value == 3.)
            _sfzWriter->addLine("loop_mode", "loop_sustain");
        break;
    default:
        break;
    }
}

void ConversionSfz::writeModulator(ModulatorData modData)
{
    // If the second source of the modulator is not set
    if (!modData.amtSrcOper.CC && modData.amtSrcOper.Index == GC_noController)
    {
        // If the first source is the key velocity
        if (!modData.srcOper.CC && modData.srcOper.Index == GC_noteOnVelocity)
        {
            // Filter cutoff modulated by the velocity
            if (modData.destOper == champ_initialFilterFc)
            {
                // Further checks
                if (modData.srcOper.Type == typeSwitch || modData.srcOper.isBipolar || modData.srcOper.isDescending)
                    return;

                _sfzWriter->addLine("fil_veltrack", modData.amount);
            }

            // Attenuation modulated by the velocity
            if (modData.destOper == champ_initialAttenuation)
            {
                // Further checks
                if (modData.srcOper.Type == typeSwitch || modData.srcOper.isBipolar)
                    return;

                int value = static_cast<int>(modData.amount / 9.6 + 0.5);
                if (!modData.srcOper.isDescending)
                    value = -value;

                _sfzWriter->addLine("amp_veltrack", value);
            }
        }

        // If the first source is the key number
        if (!modData.srcOper.CC && modData.srcOper.Index == GC_noteOnKeyNumber)
        {
            // Filter cutoff modulated by the key number
            if (modData.destOper == champ_initialFilterFc)
            {
                // Further checks
                if (modData.srcOper.Type == typeSwitch)
                    return;

                // Key center and amount
                int amount = modData.amount;
                int keyCenter = 64;
                if (modData.srcOper.isBipolar)
                    amount = modData.srcOper.isDescending ? -amount : amount;
                else
                    keyCenter = modData.srcOper.isDescending ? 128 : 0;

                _sfzWriter->addLine("fil_keytrack", roundToInt(static_cast<double>(amount) / (modData.srcOper.isBipolar ? 64 : 128)));
                _sfzWriter->addLine("fil_keycenter", keyCenter);
            }
        }
    }
}

std::string ConversionSfz::getSamplePath(EltID idSmpl, int &sampleChannel, int &linkedSampleId)
{
    // Sample already processed?
    auto mapIt = _mapSamples.find(idSmpl.indexElt);
    if (mapIt != _mapSamples.end())
    {
        linkedSampleId = _stereoIds[idSmpl.indexElt];
        sampleChannel = mapIt->second.first;
        return mapIt->second.second;
    }

    // Stereo sample?
    SFSampleLink typeSample = _sf2->get(idSmpl, champ_sfSampleType).sfLinkValue;

    // Channel
    sampleChannel = 0;
    if (typeSample == leftSample || typeSample == RomLeftSample || typeSample == linkedSample || typeSample == RomLinkedSample)
        sampleChannel = -1;
    else if (typeSample == rightSample || typeSample == RomRightSample)
        sampleChannel = 1;

    // Find the possible other channel
    linkedSampleId = -1;
    if (sampleChannel != 0)
    {
        linkedSampleId = findOtherChannel(idSmpl);
        if (linkedSampleId == -1)
            sampleChannel = 0;
    }
    _stereoIds[idSmpl.indexElt] = linkedSampleId;
    if (linkedSampleId != -1)
        _stereoIds[linkedSampleId] = idSmpl.indexElt;
    EltID idSmplLinked(elementSmpl, idSmpl.indexSf2, linkedSampleId);

    // Find a unique sample name
    std::string name;
    if (linkedSampleId != -1)
    {
        // File name
        std::string nom1 = _sf2->getQstr(idSmpl, champ_name);
        std::string nom2 = _sf2->getQstr(idSmplLinked, champ_name);
        int nb = SampleUtils::lastLettersToRemove(nom1, nom2);
        name = nom1.substr(0, nom1.size() - static_cast<size_t>(nb));
    }
    else
        name = _sf2->getQstr(idSmpl, champ_name);

    name = Utils::removeForbiddenFilePathCharacters(name);
    std::error_code ec;
    if (fs::exists(Utils::pathFromUtf8(_dirSamples + "/" + name + ".wav"), ec))
    {
        int i = 1;
        while (fs::exists(Utils::pathFromUtf8(_dirSamples + "/" + name + "-" + std::to_string(i) + ".wav"), ec))
            i++;
        name = name + "-" + std::to_string(i);
    }

    // Path of the file
    std::string path = Utils::pathToUtf8(Utils::pathFromUtf8(_dirSamples).filename()) + "/" + name + ".wav";
    if (_bankSortEnabled)
        path = "../" + path;
    if (_gmSortEnabled)
        path = "../" + path;

    // Export and save
    SampleWriterWav writer(_dirSamples + "/" + name + ".wav");
    if (linkedSampleId == -1)
    {
        // Mono sample
        writer.write(_sf2->getSound(idSmpl));
        _mapSamples[idSmpl.indexElt] = std::make_pair(0, path);
    }
    else
    {
        // Stereo, left channel first
        if (sampleChannel == 1)
            writer.write(_sf2->getSound(idSmplLinked), _sf2->getSound(idSmpl));
        else
            writer.write(_sf2->getSound(idSmpl), _sf2->getSound(idSmplLinked));

        _mapSamples[idSmpl.indexElt] = std::make_pair(sampleChannel, path);
        _mapSamples[idSmplLinked.indexElt] = std::make_pair(-sampleChannel, path);
    }

    return path;
}

int ConversionSfz::findOtherChannel(EltID idSmpl)
{
    // Linked sample
    EltID idSmplLinked(elementSmpl, idSmpl.indexSf2, _sf2->get(idSmpl, champ_wSampleLink).wValue);

    // Check that the parameters linked to the samples are the same
    if (_sf2->get(idSmpl, champ_dwStartLoop).dwValue == _sf2->get(idSmplLinked, champ_dwStartLoop).dwValue &&
        _sf2->get(idSmpl, champ_dwEndLoop).dwValue == _sf2->get(idSmplLinked, champ_dwEndLoop).dwValue &&
        _sf2->get(idSmpl, champ_dwLength).dwValue == _sf2->get(idSmplLinked, champ_dwLength).dwValue &&
        _sf2->get(idSmpl, champ_chPitchCorrection).cValue == _sf2->get(idSmplLinked, champ_chPitchCorrection).cValue &&
        _sf2->get(idSmpl, champ_byOriginalPitch).bValue == _sf2->get(idSmplLinked, champ_byOriginalPitch).bValue &&
        _sf2->get(idSmpl, champ_dwSampleRate).dwValue == _sf2->get(idSmplLinked, champ_dwSampleRate).dwValue)
        return idSmplLinked.indexElt;

    // Otherwise keep the two channels separate
    return -1;
}

int ConversionSfz::lastLettersToRemove(const std::string &str1In, const std::string &str2In)
{
    std::string str1 = Utils::toLowerAscii(str1In);
    std::string str2 = Utils::toLowerAscii(str2In);
    int nbLetters = 0;

    size_t size = 0;
    if (str1.size() == str2.size())
        size = str1.size();
    else
        return 0;

    if (size < 3 || str1.substr(0, size - 2) != str2.substr(0, size - 2))
        return 0;

    std::string fin1_3 = str1.substr(size - 3);
    std::string fin2_3 = str2.substr(size - 3);
    std::string fin1_2 = str1.substr(size - 2, 1);
    std::string fin2_2 = str2.substr(size - 2, 1);
    std::string fin1_1 = str1.substr(size - 1);
    std::string fin2_1 = str2.substr(size - 1);

    if ((fin1_3 == "(r)" && fin2_3 == "(l)") ||
        (fin1_3 == "(l)" && fin2_3 == "(r)"))
        nbLetters = 3;
    else if (((fin1_1 == "r" && fin2_1 == "l") ||
              (fin1_1 == "l" && fin2_1 == "r")) &&
             str1.substr(0, size - 1) == str2.substr(0, size - 1))
    {
        nbLetters = 1;
        if ((fin1_2 == "-" && fin2_2 == "-") ||
            (fin1_2 == "_" && fin2_2 == "_") ||
            (fin1_2 == "." && fin2_2 == "."))
            nbLetters = 2;
    }

    return nbLetters;
}

std::string ConversionSfz::getDirectoryName(int numPreset)
{
    std::string strRet = "other";

    if (numPreset < 8)
        strRet = "000-007 Piano";
    else if (numPreset < 16)
        strRet = "008-015 Chromatic percussion";
    else if (numPreset < 24)
        strRet = "016-023 Organ";
    else if (numPreset < 32)
        strRet = "024-031 Guitar";
    else if (numPreset < 40)
        strRet = "032-039 Bass";
    else if (numPreset < 48)
        strRet = "040-047 Strings";
    else if (numPreset < 56)
        strRet = "048-055 Ensemble";
    else if (numPreset < 64)
        strRet = "056-063 Brass";
    else if (numPreset < 72)
        strRet = "064-071 Reed";
    else if (numPreset < 80)
        strRet = "072-079 Pipe";
    else if (numPreset < 88)
        strRet = "080-087 Synth lead";
    else if (numPreset < 96)
        strRet = "088-095 Synth pad";
    else if (numPreset < 104)
        strRet = "096-103 Synth effects";
    else if (numPreset < 112)
        strRet = "104-111 Ethnic";
    else if (numPreset < 120)
        strRet = "112-119 Percussive";
    else if (numPreset < 128)
        strRet = "120-127 Sound effects";
    else if (numPreset == 128)
        strRet = "Percussion kit";

    return strRet;
}

std::string ConversionSfz::getDrumCategory(int numPreset)
{
    std::string strRet = "other";

    if (numPreset < 8)
        strRet = "000-007 Standard kit";
    else if (numPreset < 16)
        strRet = "008-015 Room kit";
    else if (numPreset < 24)
        strRet = "016-023 Power kit";
    else if (numPreset < 32)
        strRet = "024-031 Electronic kit";
    else if (numPreset < 40)
        strRet = "032-039 Jazz kit";
    else if (numPreset < 48)
        strRet = "040-047 Brush kit";
    else if (numPreset < 56)
        strRet = "048-055 Orchestra kit";
    else if (numPreset < 64)
        strRet = "056-063 Sound FX kit";
    else if (numPreset < 72)
        strRet = "064-071 Additional kit";
    else if (numPreset < 80)
        strRet = "072-079 Additional kit";
    else if (numPreset < 88)
        strRet = "080-087 Additional kit";
    else if (numPreset < 96)
        strRet = "088-095 Additional kit";
    else if (numPreset < 104)
        strRet = "096-103 Additional kit";
    else if (numPreset < 112)
        strRet = "104-111 Additional kit";
    else if (numPreset < 120)
        strRet = "112-119 Additional kit";
    else if (numPreset < 128)
        strRet = "120-127 Additional kit";

    return strRet;
}

bool ConversionSfz::isIncluded(SfzParamList * paramPrst, EltID idInstSmpl)
{
    // Ranges of the preset global division
    int prstMinKey = 0, prstMaxKey = 127, prstMinVel = 0, prstMaxVel = 127;
    int index = paramPrst->findAttribute(champ_keyRange);
    if (index != -1)
    {
        prstMinKey = roundToInt(paramPrst->getValue(index) / 1000);
        prstMaxKey = roundToInt(paramPrst->getValue(index) - prstMinKey * 1000);
    }
    index = paramPrst->findAttribute(champ_velRange);
    if (index != -1)
    {
        prstMinVel = roundToInt(paramPrst->getValue(index) / 1000);
        prstMaxVel = roundToInt(paramPrst->getValue(index) - prstMinVel * 1000);
    }

    // Ranges of the instrument global division
    int instMinKey = 0, instMaxKey = 127, instMinVel = 0, instMaxVel = 127;
    if (_sf2->isSet(idInstSmpl, champ_keyRange))
    {
        RangesType range = _sf2->get(idInstSmpl, champ_keyRange).rValue;
        instMinKey = range.byLo;
        instMaxKey = range.byHi;
    }
    if (_sf2->isSet(idInstSmpl, champ_velRange))
    {
        RangesType range = _sf2->get(idInstSmpl, champ_velRange).rValue;
        instMinVel = range.byLo;
        instMaxVel = range.byHi;
    }

    return instMinKey <= prstMaxKey && instMaxKey >= prstMinKey &&
           instMinVel <= prstMaxVel && instMaxVel >= prstMinVel;
}
