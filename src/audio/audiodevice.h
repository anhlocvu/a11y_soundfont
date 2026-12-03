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

#ifndef AUDIODEVICE_H
#define AUDIODEVICE_H

#include "RtAudio.h"
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

class Synth;
class AudioDeviceWatcher;

/// Enumerates system audio APIs/devices via RtAudio and streams real-time audio from Synth.
class AudioDevice
{
public:
    struct DeviceEntry
    {
        std::string name;
        std::string identifier;
        bool isDefault = false;
        uint32_t preferredSampleRate = 48000;
        std::vector<uint32_t> supportedSampleRates;
    };

    struct HostInfo
    {
        std::string apiName;
        std::string displayName;
        std::vector<DeviceEntry> outputDevices;
    };

    explicit AudioDevice(Synth * synth);
    ~AudioDevice();

    /// Enumerate compiled APIs and available output devices cleanly (safe if no devices exist).
    std::vector<HostInfo> getHostInfos();

    /// Open and start real-time audio stream using selected api/device identifier (or default if empty).
    bool initAudio(const std::string &apiName = "",
                   const std::string &deviceIdentifier = "",
                   uint32_t sampleRate = 48000,
                   uint32_t bufferSize = 512,
                   std::string * errorOut = nullptr);

    void stopAudio();
    bool isRunning() const;
    void setDevicesChangedCallback(std::function<void()> cb);

    std::string activeApi() const;
    std::string activeDevice() const;
    uint32_t activeSampleRate() const { return _activeSampleRate.load(std::memory_order_relaxed); }
    uint32_t activeBufferSize() const { return _activeBufferSize.load(std::memory_order_relaxed); }
    uint32_t activeChannels() const { return _activeChannels.load(std::memory_order_relaxed); }
    std::string lastError() const;

private:
    static int rtAudioCallback(void * outputBuffer, void * inputBuffer, unsigned int nBufferFrames,
                               double streamTime, RtAudioStreamStatus status, void * userData);
    static void rtAudioErrorCallback(RtAudioErrorType type, const std::string &errorText);

    static RtAudio::Api parseApiName(const std::string &apiName);
    static std::string apiDisplayName(RtAudio::Api api);

    Synth * _synth;
    mutable std::mutex _mutex;
    std::unique_ptr<RtAudio> _audio;
    std::vector<float> _leftBuffer;
    std::vector<float> _rightBuffer;

    std::string _activeApi;
    std::string _activeDevice;
    std::atomic<uint32_t> _activeSampleRate;
    std::atomic<uint32_t> _activeBufferSize;
    std::atomic<uint32_t> _activeChannels;
    std::string _lastError;
    std::unique_ptr<AudioDeviceWatcher> _watcher;
};

#endif // AUDIODEVICE_H
