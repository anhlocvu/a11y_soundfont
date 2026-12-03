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

#include "midirecorder.h"
#include "utils.h"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace
{
constexpr uint16_t kTicksPerQuarter = 480;
}

MidiRecorder::MidiRecorder() :
    _recording(false),
    _bpm(120.0)
{
}

void MidiRecorder::start(double bpm)
{
    std::lock_guard<std::mutex> lock(_mutex);
    _bpm = std::clamp(bpm, 20.0, 300.0);
    _events.clear();
    _startTime = std::chrono::steady_clock::now();
    _recording = true;
}

size_t MidiRecorder::eventCount() const
{
    std::lock_guard<std::mutex> lock(_mutex);
    return _events.size();
}

uint32_t MidiRecorder::currentTickLocked() const
{
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - _startTime).count();
    const double ticksPerSec = (_bpm / 60.0) * static_cast<double>(kTicksPerQuarter);
    const long long ticks = std::llround(seconds * ticksPerSec);
    return static_cast<uint32_t>(ticks > 0 ? ticks : 0);
}

bool MidiRecorder::processKey(int channel, int key, int vel)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_recording || channel < 0 || channel > 15)
        return false;

    const uint8_t ch = static_cast<uint8_t>(channel & 0x0F);
    const uint8_t note = static_cast<uint8_t>(std::clamp(key, 0, 127));
    const uint8_t velocity = static_cast<uint8_t>(std::clamp(vel, 0, 127));
    const uint8_t status = static_cast<uint8_t>((velocity > 0 ? 0x90 : 0x80) | ch);
    _events.push_back({currentTickLocked(), {status, note, velocity}});
    return false;
}

bool MidiRecorder::processControllerChanged(int channel, int num, int value)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_recording || channel < 0 || channel > 15)
        return false;

    const uint8_t ch = static_cast<uint8_t>(channel & 0x0F);
    _events.push_back({
        currentTickLocked(),
        {static_cast<uint8_t>(0xB0 | ch),
         static_cast<uint8_t>(std::clamp(num, 0, 127)),
         static_cast<uint8_t>(std::clamp(value, 0, 127))}
    });
    return false;
}

bool MidiRecorder::processBendChanged(int channel, float value)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_recording || channel < 0 || channel > 15)
        return false;

    const uint8_t ch = static_cast<uint8_t>(channel & 0x0F);
    const float clamped = std::clamp(value, -1.0f, 1.0f);
    const int bend14 = std::clamp(static_cast<int>(std::llround((clamped + 1.0f) * 8192.0f)), 0, 16383);
    _events.push_back({
        currentTickLocked(),
        {static_cast<uint8_t>(0xE0 | ch),
         static_cast<uint8_t>(bend14 & 0x7F),
         static_cast<uint8_t>((bend14 >> 7) & 0x7F)}
    });
    return false;
}

bool MidiRecorder::processProgramChanged(int channel, uint16_t bank, uint8_t preset)
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_recording || channel < 0 || channel > 15)
        return false;

    const uint8_t ch = static_cast<uint8_t>(channel & 0x0F);
    const uint32_t tick = currentTickLocked();
    _events.push_back({tick, {static_cast<uint8_t>(0xB0 | ch), 0x00, static_cast<uint8_t>((bank >> 7) & 0x7F)}});
    _events.push_back({tick, {static_cast<uint8_t>(0xB0 | ch), 0x20, static_cast<uint8_t>(bank & 0x7F)}});
    _events.push_back({tick, {static_cast<uint8_t>(0xC0 | ch), static_cast<uint8_t>(preset & 0x7F)}});
    return false;
}

void MidiRecorder::writeVarLen(std::vector<uint8_t> &out, uint32_t value)
{
    uint32_t buffer = value & 0x7F;
    while ((value >>= 7) > 0)
    {
        buffer <<= 8;
        buffer |= ((value & 0x7F) | 0x80);
    }
    while (true)
    {
        out.push_back(static_cast<uint8_t>(buffer & 0xFF));
        if (buffer & 0x80)
            buffer >>= 8;
        else
            break;
    }
}

bool MidiRecorder::stopAndSave(const std::string &utf8FilePath, std::string * errorOut)
{
    std::vector<RecordedEvent> snapshot;
    double bpm = 120.0;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _recording = false;
        snapshot = _events;
        bpm = _bpm;
    }

    std::vector<uint8_t> trackData;
    // Tempo meta-event at tick 0: FF 51 03 <us_per_quarter>
    const uint32_t usPerQuarter = static_cast<uint32_t>(std::llround(60000000.0 / bpm));
    trackData.push_back(0x00);
    trackData.push_back(0xFF);
    trackData.push_back(0x51);
    trackData.push_back(0x03);
    trackData.push_back(static_cast<uint8_t>((usPerQuarter >> 16) & 0xFF));
    trackData.push_back(static_cast<uint8_t>((usPerQuarter >> 8) & 0xFF));
    trackData.push_back(static_cast<uint8_t>(usPerQuarter & 0xFF));

    uint32_t prevTick = 0;
    for (const RecordedEvent &ev : snapshot)
    {
        const uint32_t delta = (ev.tick >= prevTick) ? (ev.tick - prevTick) : 0;
        prevTick = std::max(prevTick, ev.tick);
        writeVarLen(trackData, delta);
        trackData.insert(trackData.end(), ev.bytes.begin(), ev.bytes.end());
    }

    // End of track: 00 FF 2F 00
    trackData.push_back(0x00);
    trackData.push_back(0xFF);
    trackData.push_back(0x2F);
    trackData.push_back(0x00);

    std::ofstream out(Utils::pathFromUtf8(utf8FilePath), std::ios::binary | std::ios::trunc);
    if (!out.is_open())
    {
        if (errorOut)
            *errorOut = "Could not open MIDI output file for writing.";
        return false;
    }

    const uint8_t header[14] = {
        'M', 'T', 'h', 'd',
        0x00, 0x00, 0x00, 0x06,
        0x00, 0x00,             // format 0
        0x00, 0x01,             // 1 track
        static_cast<uint8_t>((kTicksPerQuarter >> 8) & 0xFF),
        static_cast<uint8_t>(kTicksPerQuarter & 0xFF)
    };
    out.write(reinterpret_cast<const char *>(header), sizeof(header));

    const uint32_t trkLen = static_cast<uint32_t>(trackData.size());
    const uint8_t trkHeader[8] = {
        'M', 'T', 'r', 'k',
        static_cast<uint8_t>((trkLen >> 24) & 0xFF),
        static_cast<uint8_t>((trkLen >> 16) & 0xFF),
        static_cast<uint8_t>((trkLen >> 8) & 0xFF),
        static_cast<uint8_t>(trkLen & 0xFF)
    };
    out.write(reinterpret_cast<const char *>(trkHeader), sizeof(trkHeader));
    out.write(reinterpret_cast<const char *>(trackData.data()), static_cast<std::streamsize>(trackData.size()));
    return out.good();
}
