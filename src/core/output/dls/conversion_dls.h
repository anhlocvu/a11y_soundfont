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

#ifndef CONVERSION_DLS_H
#define CONVERSION_DLS_H

#include "basetypes.h"
#include "dlsdefinitions.h"
#include <cstdint>
#include <fstream>
#include <map>
#include <string>
#include <vector>
class SoundfontManager;

// Conversion of a soundfont into a DLS level 2 file
// Each preset is an instrument whose regions are the combinations of the preset and instrument divisions
class ConversionDls
{
public:
    ConversionDls();

    /// Convert a soundfont, return an error if any
    std::string convert(const std::string &fileName, int sf2Index);

private:
    // Part of a sample
    struct Wave
    {
        int sampleId;
        uint32_t start;
        uint32_t end;
    };

    struct Region
    {
        uint8_t keyMin;
        uint8_t keyMax;
        uint8_t velMin;
        uint8_t velMax;
        int exclusiveClass;
        uint16_t keyGroup;
        uint16_t layer;
        int sampleId;
        int waveIndex;
        uint16_t unityNote;
        int16_t fineTune;
        int32_t gain;
        bool hasLoop;
        uint32_t loopType;
        uint32_t loopStart;
        uint32_t loopLength;
        uint16_t linkOptions;
        uint16_t phaseGroup;
        uint32_t channel;
        bool hasArticulation;
        std::vector<Dls::Connection> connections;
    };

    struct Instrument
    {
        std::string name;
        uint32_t bank;
        uint32_t program;
        std::vector<Region> regions;
        std::vector<Dls::Connection> connections;
    };

    // Build the instruments
    Instrument getInstrument(int presetIndex);
    void addRegions(EltID idPrstInst, Instrument &instrument, uint16_t layer);
    bool getRegion(EltID idPrstInst, EltID idInstSmpl, Region &region);
    std::vector<ModulatorData> getModulators(EltID idPrstInst, EltID idInstSmpl);
    std::vector<ModulatorData> readModulators(EltID id);
    static void overrideModulators(std::vector<ModulatorData> &modulators, const std::vector<ModulatorData> &newModulators);
    std::vector<Dls::Connection> getConnections(const std::vector<int> &generators, const std::vector<ModulatorData> &modulators);
    void addModulatorConnection(std::vector<Dls::Connection> &connections, const ModulatorData &modulator);
    void linkStereoRegions(Instrument &instrument);
    void moveCommonArticulation(Instrument &instrument);
    int getWaveIndex(int sampleId, uint32_t start, uint32_t end);

    // Write the file
    void writeInstrument(std::fstream &file, const Instrument &instrument);
    void writeWave(std::fstream &file, const Wave &wave);
    void writeInfo(std::fstream &file, const std::map<std::string, std::string> &info);
    static std::vector<uint8_t> getWaveSampleData(uint16_t unityNote, int16_t fineTune, int32_t gain, bool hasLoop,
                                                  uint32_t loopType, uint32_t loopStart, uint32_t loopLength);
    static std::vector<uint8_t> getArticulationData(const std::vector<Dls::Connection> &connections);

    // Generic functions for RIFF files
    void beginList(std::fstream &file, const char * id, const char * type);
    void endList(std::fstream &file);
    static void writeChunk(std::fstream &file, const char * id, const std::vector<uint8_t> &data);

    // Utils
    static void addConnection(std::vector<Dls::Connection> &connections, uint16_t source, uint16_t control, uint16_t destination,
                              uint16_t transform, double value);
    static bool getDlsSource(SFModulator source, uint16_t &dlsSource, uint16_t &transform, bool &isBipolar, bool &isInverted);
    static bool getDlsDestination(uint16_t champ, uint16_t &internalSource, uint16_t &destination, double &factor);
    // Connection implied by the DLS format, possibly with its default value
    static bool isImpliedConnection(const Dls::Connection &connection, bool withDefaultValue);
    static bool isEqual(const std::vector<Dls::Connection> &list1, const std::vector<Dls::Connection> &list2);
    static void appendUInt16(std::vector<uint8_t> &data, uint16_t value);
    static void appendUInt32(std::vector<uint8_t> &data, uint32_t value);

    SoundfontManager * _sm;
    int _sf2Index;
    std::vector<ModulatorData> _defaultModulators; // Of the soundfont being converted
    std::vector<Wave> _waves;
    std::vector<std::streampos> _listPositions;
};

#endif // CONVERSION_DLS_H
