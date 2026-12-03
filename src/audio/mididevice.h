/***************************************************************************
**                                                                        **
**  Polyphone / a11y soundfont                                            **
**  Copyright (C) 2013-2026 Davy Triponney / a11y soundfont contributors  **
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
***************************************************************************/

#ifndef MIDIDEVICE_H
#define MIDIDEVICE_H

#include "RtMidi.h"
#include "imidilistener.h"
#include "midiprocessor.h"
#include "soundfontmanager.h"
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

class MidiDevice : public ISoundfontListener, public IMidiListener
{
public:
    MidiDevice(SoundfontManager * soundfontManager = nullptr, IMidiListener * synthListener = nullptr);
    ~MidiDevice() override;

    void setTargetListener(IMidiListener * target);
    void setRecorderListener(IMidiListener * recorder);

    /// Map external channel/program selection when triggering presets.
    void setCurrentId(const EltID &id);
    EltID currentId() const;

    /// Available MIDI input ports: pair(index key e.g. "0#PortName", displayName)
    std::vector<std::pair<std::string, std::string>> getMidiList();
    bool openMidiPort(const std::string &portIdentifier, std::string * errorOut = nullptr);
    void closeMidiPort();
    bool isPortOpen() const;

    MidiProcessor * midiProcessor() { return &_midiProcessor; }
    void stopAll();

    // Direct message entry point (also useful in tests and virtual QWERTY keyboard)
    void processMidiMessage(const unsigned char * data, size_t length, bool external = true);
    void sendKeyOn(int channel, int key, int vel);
    void sendKeyOff(int channel, int key);
    void sendController(int channel, int cc, int value);
    void sendPitchBend(int channel, float value);

    // ISoundfontListener overrides
    void onInputModulatorChanged(int controllerNumber, bool isBipolar, bool isDescending) override;

    // IMidiListener overrides
    bool processKey(int channel, int key, int vel) override;
    bool processPolyPressureChanged(int channel, int key, int pressure) override;
    bool processMonoPressureChanged(int channel, int value) override;
    bool processControllerChanged(int channel, int num, int value) override;
    bool processBendChanged(int channel, float value) override;
    bool processProgramChanged(int channel, uint16_t bank, uint8_t preset) override;
    bool processRPNChanged(int channel, int parameter, int value, bool isRegistered, int trigger) override;

private:
    static void rtMidiCallback(double deltatime, std::vector<unsigned char> * message, void * userData);

    SoundfontManager * _sm;
    MidiProcessor _midiProcessor;
    mutable std::recursive_mutex _processorMutex;
    mutable std::mutex _mutex;
    std::unique_ptr<RtMidiIn> _midiIn;
    IMidiListener * _targetListener;
    IMidiListener * _recorderListener;
    EltID _currentId;
};

#endif // MIDIDEVICE_H
