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

#include "fileplayer.h"
#include "utils.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#ifdef _WIN32
#include <windows.h>
#define ENABLE_SNDFILE_WINDOWS_PROTOTYPES 1
#endif
#include <sndfile.h>

FilePlayer::FilePlayer(uint32_t sampleRate) :
    _outputSampleRate(sampleRate > 0 ? sampleRate : 48000),
    _fileSampleRate(44100),
    _position(0.0),
    _isPlaying(false)
{
}

void FilePlayer::setSampleRate(uint32_t sampleRate)
{
    if (sampleRate > 0)
        _outputSampleRate.store(sampleRate, std::memory_order_relaxed);
}

void FilePlayer::setOnFinished(std::function<void()> callback)
{
    std::lock_guard<std::mutex> lock(_mutex);
    _onFinished = std::move(callback);
}

bool FilePlayer::play(const std::string &utf8FilePath, std::string * errorOut)
{
    SF_INFO info{};
#ifdef _WIN32
    SNDFILE * file = sf_wchar_open(Utils::pathFromUtf8(utf8FilePath).c_str(), SFM_READ, &info);
#else
    SNDFILE * file = sf_open(utf8FilePath.c_str(), SFM_READ, &info);
#endif
    if (file == nullptr)
    {
        if (errorOut)
            *errorOut = sf_strerror(nullptr);
        return false;
    }

    if (info.frames <= 0 || info.channels <= 0 || info.samplerate <= 0)
    {
        sf_close(file);
        if (errorOut)
            *errorOut = "Audio file is empty or has invalid metadata.";
        return false;
    }

    const size_t totalSamples = static_cast<size_t>(info.frames) * static_cast<size_t>(info.channels);
    std::vector<float> interleaved(totalSamples);
    const sf_count_t framesRead = sf_readf_float(file, interleaved.data(), info.frames);
    sf_close(file);

    if (framesRead <= 0)
    {
        if (errorOut)
            *errorOut = "Failed to decode audio samples from file.";
        return false;
    }

    std::vector<float> left(static_cast<size_t>(framesRead));
    std::vector<float> right(static_cast<size_t>(framesRead));
    const int ch = info.channels;
    for (sf_count_t i = 0; i < framesRead; ++i)
    {
        left[static_cast<size_t>(i)] = interleaved[static_cast<size_t>(i) * ch];
        right[static_cast<size_t>(i)] = (ch >= 2) ? interleaved[static_cast<size_t>(i) * ch + 1]
                                                 : left[static_cast<size_t>(i)];
    }

    {
        std::lock_guard<std::mutex> lock(_mutex);
        _left = std::move(left);
        _right = std::move(right);
        _fileSampleRate = static_cast<uint32_t>(info.samplerate);
        _position = 0.0;
        _isPlaying.store(true);
    }
    return true;
}

void FilePlayer::stop()
{
    _isPlaying.store(false);
}

void FilePlayer::addData(float * dataL, float * dataR, uint32_t len)
{
    if (!_isPlaying.load())
        return;

    std::function<void()> finishedCb;
    bool finished = false;
    {
        std::unique_lock<std::mutex> lock(_mutex, std::try_to_lock);
        if (!lock.owns_lock() || !_isPlaying.load() || _left.empty())
            return;

        const double ratio = static_cast<double>(_fileSampleRate) /
                             static_cast<double>(_outputSampleRate.load(std::memory_order_relaxed));
        const size_t frameCount = _left.size();
        for (uint32_t i = 0; i < len; ++i)
        {
            const size_t idx0 = static_cast<size_t>(_position);
            if (idx0 >= frameCount)
            {
                finished = true;
                break;
            }
            const size_t idx1 = std::min(idx0 + 1, frameCount - 1);
            const float frac = static_cast<float>(_position - static_cast<double>(idx0));
            const float lVal = _left[idx0] + (_left[idx1] - _left[idx0]) * frac;
            const float rVal = _right[idx0] + (_right[idx1] - _right[idx0]) * frac;
            if (dataL != nullptr)
                dataL[i] += lVal;
            if (dataR != nullptr)
                dataR[i] += rVal;
            _position += ratio;
        }

        if (finished)
        {
            _isPlaying.store(false);
            finishedCb = _onFinished;
        }
    }

    if (finished && finishedCb)
        finishedCb();
}
