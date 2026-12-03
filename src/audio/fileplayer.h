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

#ifndef FILEPLAYER_H
#define FILEPLAYER_H

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

/// Loads an audio file (WAV/FLAC/OGG) into memory and mixes it cleanly into stereo playback.
class FilePlayer
{
public:
    explicit FilePlayer(uint32_t sampleRate = 48000);

    void setSampleRate(uint32_t sampleRate);
    bool play(const std::string &utf8FilePath, std::string * errorOut = nullptr);
    void stop();
    bool isPlaying() const { return _isPlaying.load(); }

    void setOnFinished(std::function<void()> callback);
    void addData(float * dataL, float * dataR, uint32_t len);

private:
    std::atomic<uint32_t> _outputSampleRate;
    mutable std::mutex _mutex;
    std::vector<float> _left;
    std::vector<float> _right;
    uint32_t _fileSampleRate;
    double _position;
    std::atomic<bool> _isPlaying;
    std::function<void()> _onFinished;
};

#endif // FILEPLAYER_H
