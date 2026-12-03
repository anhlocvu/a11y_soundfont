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

#ifndef SOUNDENGINE_H
#define SOUNDENGINE_H

#include "synthbuses.h"
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>

class VoiceList;

/// Worker thread rendering SynthCore voices in parallel into thread-local SynthBuses.
class SoundEngine
{
public:
    explicit SoundEngine(VoiceList * voiceList);
    ~SoundEngine();

    void reserve(uint32_t maxBlockSize);
    void start();
    void stop();

    void beginCompute(uint32_t chunkLen);
    void waitDone();

    SynthBuses & buses() { return _buses; }
    uint32_t lastVoiceCount() const { return _lastVoiceCount; }
    double lastComputeSeconds() const { return _lastComputeSeconds; }

private:
    void workerLoop();

    VoiceList * _voiceList;
    SynthBuses _buses;
    std::thread _thread;
    std::mutex _mutex;
    std::condition_variable _cvWork;
    std::condition_variable _cvDone;
    uint32_t _currentLen;
    uint32_t _lastVoiceCount;
    double _lastComputeSeconds;
    bool _running;
    bool _hasWork;
    bool _done;
    bool _stopRequested;
};

#endif // SOUNDENGINE_H
