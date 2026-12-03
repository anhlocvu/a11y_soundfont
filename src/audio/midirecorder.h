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

#ifndef MIDIRECORDER_H
#define MIDIRECORDER_H

#include "imidilistener.h"
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

/// Records live MIDI events with wall-clock timing and saves them as a Standard MIDI File (.mid).
class MidiRecorder : public IMidiListener
{
public:
    MidiRecorder();

    void start(double bpm = 120.0);
    bool stopAndSave(const std::string &utf8FilePath, std::string * errorOut = nullptr);
    bool isRecording() const { std::lock_guard<std::mutex> lock(_mutex); return _recording; }
    size_t eventCount() const;

    bool processKey(int channel, int key, int vel) override;
    bool processControllerChanged(int channel, int num, int value) override;
    bool processBendChanged(int channel, float value) override;
    bool processProgramChanged(int channel, uint16_t bank, uint8_t preset) override;

private:
    struct RecordedEvent
    {
        uint32_t tick;
        std::vector<uint8_t> bytes;
    };

    uint32_t currentTickLocked() const;
    static void writeVarLen(std::vector<uint8_t> &out, uint32_t value);

    mutable std::mutex _mutex;
    bool _recording;
    double _bpm;
    std::chrono::steady_clock::time_point _startTime;
    std::vector<RecordedEvent> _events;
};

#endif // MIDIRECORDER_H
