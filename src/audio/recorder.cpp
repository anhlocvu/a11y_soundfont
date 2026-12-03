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

#include "recorder.h"
#include "utils.h"
#include <algorithm>
#ifdef _WIN32
#include <windows.h>
#define ENABLE_SNDFILE_WINDOWS_PROTOTYPES 1
#endif
#include <sndfile.h>

Recorder::Recorder() :
    _file(nullptr),
    _ring(kRingCapacity, 0.0f),
    _writePos(0),
    _readPos(0),
    _isRecording(false),
    _isPaused(false),
    _stopRequested(false)
{
}

Recorder::~Recorder()
{
    endRecord();
}

bool Recorder::startRecord(const std::string &utf8FilePath, uint32_t sampleRate, std::string * errorOut)
{
    endRecord();

    if (sampleRate == 0)
        sampleRate = 48000;

    SF_INFO info{};
    info.samplerate = static_cast<int>(sampleRate);
    info.channels = 2;
    info.format = SF_FORMAT_WAV | SF_FORMAT_PCM_24;

#ifdef _WIN32
    _file = sf_wchar_open(Utils::pathFromUtf8(utf8FilePath).c_str(), SFM_WRITE, &info);
#else
    _file = sf_open(utf8FilePath.c_str(), SFM_WRITE, &info);
#endif
    if (_file == nullptr)
    {
        if (errorOut)
            *errorOut = sf_strerror(nullptr);
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_ring.size() != kRingCapacity)
            _ring.assign(kRingCapacity, 0.0f);
        _writePos.store(0, std::memory_order_relaxed);
        _readPos.store(0, std::memory_order_relaxed);
        _stopRequested.store(false);
        _isPaused.store(false);
        _isRecording.store(true);
    }
    _writerThread = std::thread(&Recorder::writerLoop, this);
    return true;
}

void Recorder::pause(bool isPaused)
{
    _isPaused.store(isPaused);
}

void Recorder::endRecord()
{
    if (!_isRecording.exchange(false) && !_writerThread.joinable())
        return;

    {
        std::lock_guard<std::mutex> lock(_mutex);
        _stopRequested.store(true);
    }
    _cv.notify_one();

    if (_writerThread.joinable())
        _writerThread.join();

    if (_file != nullptr)
    {
        sf_write_sync(static_cast<SNDFILE *>(_file));
        sf_close(static_cast<SNDFILE *>(_file));
        _file = nullptr;
    }
}

void Recorder::addData(const float * dataL, const float * dataR, uint32_t len)
{
    if (!_isRecording.load(std::memory_order_acquire) || _isPaused.load(std::memory_order_relaxed) ||
        len == 0 || dataL == nullptr || dataR == nullptr)
        return;

    const size_t w = _writePos.load(std::memory_order_relaxed);
    const size_t r = _readPos.load(std::memory_order_acquire);
    const size_t avail = kRingCapacity - 1 - (w - r);
    const size_t needed = static_cast<size_t>(len) * 2;
    const size_t toWrite = std::min(avail, needed) & ~static_cast<size_t>(1);
    if (toWrite == 0)
        return;

    const size_t frames = toWrite / 2;
    for (size_t i = 0; i < frames; ++i)
    {
        _ring[(w + i * 2) % kRingCapacity] = std::clamp(dataL[i], -1.0f, 1.0f);
        _ring[(w + i * 2 + 1) % kRingCapacity] = std::clamp(dataR[i], -1.0f, 1.0f);
    }
    _writePos.store(w + toWrite, std::memory_order_release);
    _cv.notify_one();
}

void Recorder::writerLoop()
{
    std::vector<float> localChunk;
    localChunk.reserve(8192);
    while (true)
    {
        {
            std::unique_lock<std::mutex> lock(_mutex);
            _cv.wait_for(lock, std::chrono::milliseconds(50), [this]() {
                return (_writePos.load(std::memory_order_acquire) > _readPos.load(std::memory_order_relaxed)) ||
                       _stopRequested.load(std::memory_order_acquire);
            });
        }

        const size_t w = _writePos.load(std::memory_order_acquire);
        const size_t r = _readPos.load(std::memory_order_relaxed);
        const size_t avail = w - r;
        if (avail >= 2)
        {
            const size_t count = avail & ~static_cast<size_t>(1);
            localChunk.resize(count);
            for (size_t i = 0; i < count; ++i)
                localChunk[i] = _ring[(r + i) % kRingCapacity];
            _readPos.store(r + count, std::memory_order_release);
            if (_file != nullptr)
                sf_writef_float(static_cast<SNDFILE *>(_file), localChunk.data(), static_cast<sf_count_t>(count / 2));
        }
        else if (_stopRequested.load(std::memory_order_acquire))
        {
            break;
        }
    }
}
