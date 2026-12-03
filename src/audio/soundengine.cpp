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

#include "soundengine.h"
#include "voicelist.h"
#include <chrono>

SoundEngine::SoundEngine(VoiceList * voiceList) :
    _voiceList(voiceList),
    _currentLen(0),
    _lastVoiceCount(0),
    _lastComputeSeconds(0.0),
    _running(false),
    _hasWork(false),
    _done(true),
    _stopRequested(false)
{
}

SoundEngine::~SoundEngine()
{
    stop();
}

void SoundEngine::reserve(uint32_t maxBlockSize)
{
    _buses.reserve(maxBlockSize, false);
}

void SoundEngine::start()
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (_running)
        return;
    _stopRequested = false;
    _hasWork = false;
    _done = true;
    _running = true;
    _thread = std::thread(&SoundEngine::workerLoop, this);
}

void SoundEngine::stop()
{
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (!_running)
            return;
        _stopRequested = true;
        _hasWork = false;
    }
    _cvWork.notify_all();
    if (_thread.joinable())
        _thread.join();

    std::lock_guard<std::mutex> lock(_mutex);
    _running = false;
    _done = true;
    _cvDone.notify_all();
}

void SoundEngine::beginCompute(uint32_t chunkLen)
{
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _currentLen = chunkLen;
        _done = false;
        _hasWork = true;
    }
    _cvWork.notify_one();
}

void SoundEngine::waitDone()
{
    std::unique_lock<std::mutex> lock(_mutex);
    _cvDone.wait(lock, [this]() { return _done; });
}

void SoundEngine::workerLoop()
{
    while (true)
    {
        uint32_t len = 0;
        {
            std::unique_lock<std::mutex> lock(_mutex);
            _cvWork.wait(lock, [this]() { return _hasWork || _stopRequested; });
            if (_stopRequested)
                break;
            len = _currentLen;
            _hasWork = false;
        }

        const auto tStart = std::chrono::steady_clock::now();
        _buses.clear(len);
        bool leftInitialized = false;
        bool rightInitialized = false;
        uint32_t voiceCount = 0;
        if (_voiceList != nullptr)
        {
            Voice * voice = nullptr;
            while ((voice = _voiceList->getNextVoiceToCompute()) != nullptr)
            {
                _buses.addVoice(voice, len, leftInitialized, rightInitialized);
                ++voiceCount;
            }
        }
        const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - tStart).count();

        {
            std::lock_guard<std::mutex> lock(_mutex);
            _lastVoiceCount = voiceCount;
            _lastComputeSeconds = elapsed;
            _done = true;
        }
        _cvDone.notify_one();
    }
}
