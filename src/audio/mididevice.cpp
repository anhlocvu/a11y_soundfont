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

#include "mididevice.h"
#include <algorithm>
#include <cstdlib>

MidiDevice::MidiDevice(SoundfontManager * soundfontManager, IMidiListener * synthListener) :
    _sm(soundfontManager),
    _targetListener(synthListener),
    _recorderListener(nullptr),
    _currentId(elementUnknown)
{
    _midiProcessor.setListener(this);
    if (_sm != nullptr)
        _sm->addListener(this);
}

MidiDevice::~MidiDevice()
{
    closeMidiPort();
    if (_sm != nullptr)
        _sm->removeListener(this);
    _midiProcessor.setListener(nullptr);
}

void MidiDevice::setTargetListener(IMidiListener * target)
{
    std::lock_guard<std::mutex> lock(_mutex);
    _targetListener = target;
}

void MidiDevice::setRecorderListener(IMidiListener * recorder)
{
    std::lock_guard<std::mutex> lock(_mutex);
    _recorderListener = recorder;
}

void MidiDevice::setCurrentId(const EltID &id)
{
    std::lock_guard<std::mutex> lock(_mutex);
    _currentId = id;
}

EltID MidiDevice::currentId() const
{
    std::lock_guard<std::mutex> lock(_mutex);
    return _currentId;
}

std::vector<std::pair<std::string, std::string>> MidiDevice::getMidiList()
{
    std::vector<std::pair<std::string, std::string>> list;
    try
    {
        RtMidiIn midiIn(RtMidi::UNSPECIFIED, "a11y_soundfont_probe");
        const unsigned int count = midiIn.getPortCount();
        for (unsigned int i = 0; i < count; ++i)
        {
            const std::string portName = midiIn.getPortName(i);
            list.emplace_back(std::to_string(i) + "#" + portName, portName);
        }
    }
    catch (const RtMidiError &)
    {
    }
    return list;
}

bool MidiDevice::openMidiPort(const std::string &portIdentifier, std::string * errorOut)
{
    closeMidiPort();

    if (portIdentifier.empty() || portIdentifier == "none")
        return true;

    try
    {
        auto midiIn = std::make_unique<RtMidiIn>(RtMidi::UNSPECIFIED, "a11y soundfont");
        const unsigned int count = midiIn->getPortCount();
        if (count == 0)
        {
            if (errorOut)
                *errorOut = "No MIDI input ports found.";
            return false;
        }

        unsigned int selectedIndex = count;
        const size_t hashPos = portIdentifier.find('#');
        const std::string targetName = (hashPos != std::string::npos)
            ? portIdentifier.substr(hashPos + 1)
            : portIdentifier;

        for (unsigned int i = 0; i < count; ++i)
        {
            if (midiIn->getPortName(i) == targetName)
            {
                selectedIndex = i;
                break;
            }
        }

        if (selectedIndex >= count && hashPos != std::string::npos && hashPos > 0)
        {
            char * endPtr = nullptr;
            const unsigned long parsedIdx = std::strtoul(portIdentifier.c_str(), &endPtr, 10);
            if (endPtr == portIdentifier.c_str() + hashPos && parsedIdx < count)
                selectedIndex = static_cast<unsigned int>(parsedIdx);
        }

        if (selectedIndex >= count)
        {
            if (errorOut)
                *errorOut = "MIDI port not found: " + portIdentifier;
            return false;
        }

        midiIn->setCallback(&MidiDevice::rtMidiCallback, this);
        midiIn->ignoreTypes(true, true, true);
        midiIn->openPort(selectedIndex, "a11y soundfont Input");

        std::lock_guard<std::mutex> lock(_mutex);
        _midiIn = std::move(midiIn);
        return true;
    }
    catch (const RtMidiError &err)
    {
        if (errorOut)
            *errorOut = err.getMessage();
        return false;
    }
}

void MidiDevice::closeMidiPort()
{
    std::unique_ptr<RtMidiIn> toClose;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        toClose = std::move(_midiIn);
    }
    if (toClose != nullptr)
    {
        try
        {
            if (toClose->isPortOpen())
                toClose->closePort();
        }
        catch (const RtMidiError &)
        {
        }
    }
}

bool MidiDevice::isPortOpen() const
{
    std::lock_guard<std::mutex> lock(_mutex);
    return _midiIn != nullptr && _midiIn->isPortOpen();
}

void MidiDevice::stopAll()
{
    std::lock_guard<std::recursive_mutex> lock(_processorMutex);
    _midiProcessor.stopAll();
}

void MidiDevice::processMidiMessage(const unsigned char * data, size_t length, bool external)
{
    if (data != nullptr && length > 0)
    {
        std::lock_guard<std::recursive_mutex> lock(_processorMutex);
        _midiProcessor.processMidiMessage(data, length, external);
    }
}

void MidiDevice::sendKeyOn(int channel, int key, int vel)
{
    std::lock_guard<std::recursive_mutex> lock(_processorMutex);
    _midiProcessor.processKeyOn(channel, key, vel);
}

void MidiDevice::sendKeyOff(int channel, int key)
{
    std::lock_guard<std::recursive_mutex> lock(_processorMutex);
    _midiProcessor.processKeyOff(channel, key);
}

void MidiDevice::sendController(int channel, int cc, int value)
{
    std::lock_guard<std::recursive_mutex> lock(_processorMutex);
    _midiProcessor.processControllerChanged(false, channel, cc, value);
}

void MidiDevice::sendPitchBend(int channel, float value)
{
    std::lock_guard<std::recursive_mutex> lock(_processorMutex);
    _midiProcessor.processBendChanged(channel, value);
}

void MidiDevice::onInputModulatorChanged(int controllerNumber, bool isBipolar, bool isDescending)
{
    std::lock_guard<std::recursive_mutex> lock(_processorMutex);
    _midiProcessor.setDefaultControllerValue(controllerNumber, isBipolar, isDescending);
}

void MidiDevice::rtMidiCallback(double /*deltatime*/, std::vector<unsigned char> * message, void * userData)
{
    auto * self = static_cast<MidiDevice *>(userData);
    if (self != nullptr && message != nullptr && !message->empty())
        self->processMidiMessage(message->data(), message->size(), true);
}

bool MidiDevice::processKey(int channel, int key, int vel)
{
    IMidiListener * target = nullptr;
    IMidiListener * rec = nullptr;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        target = _targetListener;
        rec = _recorderListener;
    }
    if (rec != nullptr)
        rec->processKey(channel, key, vel);
    if (target != nullptr)
        return target->processKey(channel, key, vel);
    return false;
}

bool MidiDevice::processPolyPressureChanged(int channel, int key, int pressure)
{
    IMidiListener * target = nullptr;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        target = _targetListener;
    }
    return target ? target->processPolyPressureChanged(channel, key, pressure) : false;
}

bool MidiDevice::processMonoPressureChanged(int channel, int value)
{
    IMidiListener * target = nullptr;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        target = _targetListener;
    }
    return target ? target->processMonoPressureChanged(channel, value) : false;
}

bool MidiDevice::processControllerChanged(int channel, int num, int value)
{
    IMidiListener * target = nullptr;
    IMidiListener * rec = nullptr;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        target = _targetListener;
        rec = _recorderListener;
    }
    if (rec != nullptr)
        rec->processControllerChanged(channel, num, value);
    return target ? target->processControllerChanged(channel, num, value) : false;
}

bool MidiDevice::processBendChanged(int channel, float value)
{
    IMidiListener * target = nullptr;
    IMidiListener * rec = nullptr;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        target = _targetListener;
        rec = _recorderListener;
    }
    if (rec != nullptr)
        rec->processBendChanged(channel, value);
    return target ? target->processBendChanged(channel, value) : false;
}

bool MidiDevice::processProgramChanged(int channel, uint16_t bank, uint8_t preset)
{
    IMidiListener * target = nullptr;
    IMidiListener * rec = nullptr;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        target = _targetListener;
        rec = _recorderListener;
    }
    if (rec != nullptr)
        rec->processProgramChanged(channel, bank, preset);
    return target ? target->processProgramChanged(channel, bank, preset) : false;
}

bool MidiDevice::processRPNChanged(int channel, int parameter, int value, bool isRegistered, int trigger)
{
    IMidiListener * target = nullptr;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        target = _targetListener;
    }
    return target ? target->processRPNChanged(channel, parameter, value, isRegistered, trigger) : false;
}
