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

#ifndef RECORDER_H
#define RECORDER_H

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

/// Streams real-time stereo synth output to a 24-bit WAV file on a dedicated writer thread.
class Recorder
{
public:
    Recorder();
    ~Recorder();

    bool startRecord(const std::string &utf8FilePath, uint32_t sampleRate, std::string * errorOut = nullptr);
    void pause(bool isPaused);
    void endRecord();

    bool isRecording() const { return _isRecording.load(); }
    bool isPaused() const { return _isPaused.load(); }

    /// Called on audio thread: non-blocking best-effort copy into pending chunks.
    void addData(const float * dataL, const float * dataR, uint32_t len);

private:
    void writerLoop();

    static constexpr size_t kRingCapacity = 262144; // Pre-allocated stereo float slots (zero RT alloc)

    void * _file;
    std::thread _writerThread;
    std::mutex _mutex;
    std::condition_variable _cv;
    std::vector<float> _ring;
    std::atomic<size_t> _writePos;
    std::atomic<size_t> _readPos;
    std::atomic<bool> _isRecording;
    std::atomic<bool> _isPaused;
    std::atomic<bool> _stopRequested;
};

#endif // RECORDER_H
