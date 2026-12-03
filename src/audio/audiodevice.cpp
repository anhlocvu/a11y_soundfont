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

#include "audiodevice.h"
#include "audiodevicewatcher.h"
#include "synth.h"
#include "utils.h"
#include <algorithm>
#include <cstring>

namespace
{
std::string g_lastRtAudioError;
std::mutex g_rtAudioErrorMutex;
}

AudioDevice::AudioDevice(Synth * synth) :
    _synth(synth),
    _activeSampleRate(48000),
    _activeBufferSize(512),
    _activeChannels(2)
{
    _watcher = std::make_unique<AudioDeviceWatcher>();
}

AudioDevice::~AudioDevice()
{
    _watcher.reset();
    stopAudio();
}

void AudioDevice::setDevicesChangedCallback(std::function<void()> cb)
{
    if (_watcher != nullptr)
        _watcher->setCallback(std::move(cb));
}

void AudioDevice::rtAudioErrorCallback(RtAudioErrorType /*type*/, const std::string &errorText)
{
    std::lock_guard<std::mutex> lock(g_rtAudioErrorMutex);
    g_lastRtAudioError = errorText;
}

RtAudio::Api AudioDevice::parseApiName(const std::string &apiName)
{
    const std::string lower = Utils::toLowerAscii(Utils::trim(apiName));
    if (lower == "wasapi")
        return RtAudio::WINDOWS_WASAPI;
    if (lower == "ds" || lower == "directsound")
        return RtAudio::WINDOWS_DS;
    if (lower == "asio")
        return RtAudio::WINDOWS_ASIO;
    if (lower == "core" || lower == "coreaudio")
        return RtAudio::MACOSX_CORE;
    if (lower == "alsa")
        return RtAudio::LINUX_ALSA;
    if (lower == "jack")
        return RtAudio::UNIX_JACK;
    if (lower == "pulse")
        return RtAudio::LINUX_PULSE;
    return RtAudio::UNSPECIFIED;
}

std::string AudioDevice::apiDisplayName(RtAudio::Api api)
{
    std::string display = RtAudio::getApiDisplayName(api);
    if (!display.empty())
        return display;
    return RtAudio::getApiName(api);
}

std::vector<AudioDevice::HostInfo> AudioDevice::getHostInfos()
{
    std::vector<HostInfo> hosts;
    std::vector<RtAudio::Api> apis;
    RtAudio::getCompiledApi(apis);

    for (RtAudio::Api api : apis)
    {
        HostInfo host;
        host.apiName = RtAudio::getApiName(api);
        host.displayName = apiDisplayName(api);

        RtAudio probe(api, [](RtAudioErrorType type, const std::string &err) {
            AudioDevice::rtAudioErrorCallback(type, err);
        });
        const std::vector<unsigned int> ids = probe.getDeviceIds();
        for (unsigned int id : ids)
        {
            const RtAudio::DeviceInfo info = probe.getDeviceInfo(id);
            if (info.ID == 0 || info.outputChannels == 0)
                continue;
            DeviceEntry dev;
            dev.name = info.name;
            dev.identifier = host.apiName + "/" + info.name;
            dev.isDefault = info.isDefaultOutput;
            dev.preferredSampleRate = info.preferredSampleRate > 0 ? info.preferredSampleRate : 48000;
            for (unsigned int sr : info.sampleRates)
                dev.supportedSampleRates.push_back(sr);
            host.outputDevices.push_back(std::move(dev));
        }

        if (!host.outputDevices.empty())
            hosts.push_back(std::move(host));
    }

    return hosts;
}

bool AudioDevice::initAudio(const std::string &apiName,
                            const std::string &deviceIdentifier,
                            uint32_t sampleRate,
                            uint32_t bufferSize,
                            std::string * errorOut)
{
    stopAudio();

    std::lock_guard<std::mutex> lock(_mutex);
    if (_audio != nullptr)
    {
        if (_audio->isStreamRunning())
            _audio->stopStream();
        if (_audio->isStreamOpen())
            _audio->closeStream();
        _audio.reset();
    }
    _lastError.clear();

    RtAudio::Api requestedApi = parseApiName(apiName);
    if (requestedApi == RtAudio::UNSPECIFIED)
    {
        std::vector<RtAudio::Api> compiled;
        RtAudio::getCompiledApi(compiled);
        if (std::find(compiled.begin(), compiled.end(), RtAudio::WINDOWS_WASAPI) != compiled.end())
            requestedApi = RtAudio::WINDOWS_WASAPI;
        else if (!compiled.empty())
            requestedApi = compiled.front();
    }

    _audio = std::make_unique<RtAudio>(requestedApi, [](RtAudioErrorType type, const std::string &err) {
        AudioDevice::rtAudioErrorCallback(type, err);
    });
    const std::string resolvedApiName = RtAudio::getApiName(_audio->getCurrentApi());

    unsigned int selectedDeviceId = _audio->getDefaultOutputDevice();
    std::string selectedName;

    if (!deviceIdentifier.empty())
    {
        for (unsigned int id : _audio->getDeviceIds())
        {
            const RtAudio::DeviceInfo info = _audio->getDeviceInfo(id);
            if (info.ID == 0 || info.outputChannels == 0)
                continue;
            const std::string fullId = resolvedApiName + "/" + info.name;
            if (fullId == deviceIdentifier || info.name == deviceIdentifier)
            {
                selectedDeviceId = info.ID;
                selectedName = info.name;
                break;
            }
        }
    }

    if (selectedDeviceId == 0)
    {
        _lastError = "No active audio output device available.";
        if (errorOut)
            *errorOut = _lastError;
        _audio.reset();
        return false;
    }

    const RtAudio::DeviceInfo devInfo = _audio->getDeviceInfo(selectedDeviceId);
    if (selectedName.empty())
        selectedName = devInfo.name;

    if (sampleRate == 0)
        sampleRate = devInfo.preferredSampleRate > 0 ? devInfo.preferredSampleRate : 48000;
    if (bufferSize == 0)
        bufferSize = 512;

    unsigned int frames = bufferSize;
    RtAudio::StreamParameters outParams{};
    outParams.deviceId = selectedDeviceId;
    outParams.nChannels = std::min<unsigned int>(2, std::max<unsigned int>(1, devInfo.outputChannels));
    outParams.firstChannel = 0;

    RtAudio::StreamOptions options{};
    options.flags = RTAUDIO_SCHEDULE_REALTIME | RTAUDIO_MINIMIZE_LATENCY;

    _leftBuffer.assign(std::max<unsigned int>(frames, 4096), 0.0f);
    _rightBuffer.assign(std::max<unsigned int>(frames, 4096), 0.0f);
    _activeChannels.store(outParams.nChannels, std::memory_order_relaxed);

    RtAudioErrorType err = _audio->openStream(
        &outParams, nullptr, RTAUDIO_FLOAT32, sampleRate, &frames,
        &AudioDevice::rtAudioCallback, this, &options);

    if (err != RTAUDIO_NO_ERROR)
    {
        _lastError = _audio->getErrorText();
        if (errorOut)
            *errorOut = _lastError;
        _audio.reset();
        _activeChannels.store(0, std::memory_order_relaxed);
        return false;
    }

    if (frames > _leftBuffer.size())
    {
        _leftBuffer.assign(frames, 0.0f);
        _rightBuffer.assign(frames, 0.0f);
    }
    if (_synth != nullptr)
        _synth->setSampleRateAndBufferSize(sampleRate, std::max<uint32_t>(frames, 512));

    err = _audio->startStream();
    if (err != RTAUDIO_NO_ERROR)
    {
        _lastError = _audio->getErrorText();
        if (errorOut)
            *errorOut = _lastError;
        if (_audio->isStreamOpen())
            _audio->closeStream();
        _audio.reset();
        _activeChannels.store(0, std::memory_order_relaxed);
        return false;
    }

    _activeApi = resolvedApiName;
    _activeDevice = selectedName;
    _activeSampleRate.store(sampleRate, std::memory_order_relaxed);
    _activeBufferSize.store(frames, std::memory_order_relaxed);
    return true;
}

void AudioDevice::stopAudio()
{
    std::unique_ptr<RtAudio> toClose;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        toClose = std::move(_audio);
        _activeApi.clear();
        _activeDevice.clear();
        _activeChannels.store(0, std::memory_order_relaxed);
    }
    if (toClose != nullptr)
    {
        if (toClose->isStreamRunning())
            toClose->stopStream();
        if (toClose->isStreamOpen())
            toClose->closeStream();
    }
}

bool AudioDevice::isRunning() const
{
    std::lock_guard<std::mutex> lock(_mutex);
    return _audio != nullptr && _audio->isStreamRunning();
}

std::string AudioDevice::activeApi() const
{
    std::lock_guard<std::mutex> lock(_mutex);
    return _activeApi;
}

std::string AudioDevice::activeDevice() const
{
    std::lock_guard<std::mutex> lock(_mutex);
    return _activeDevice;
}

std::string AudioDevice::lastError() const
{
    std::lock_guard<std::mutex> lock(_mutex);
    if (!_lastError.empty())
        return _lastError;
    std::lock_guard<std::mutex> gLock(g_rtAudioErrorMutex);
    return g_lastRtAudioError;
}

int AudioDevice::rtAudioCallback(void * outputBuffer, void * /*inputBuffer*/, unsigned int nBufferFrames,
                                 double /*streamTime*/, RtAudioStreamStatus /*status*/, void * userData)
{
    auto * self = static_cast<AudioDevice *>(userData);
    auto * out = static_cast<float *>(outputBuffer);
    if (self == nullptr || out == nullptr || nBufferFrames == 0)
        return 0;

    const uint32_t channels = std::max<uint32_t>(1u, self->_activeChannels.load(std::memory_order_relaxed));
    if (self->_synth == nullptr || nBufferFrames > self->_leftBuffer.size())
    {
        std::memset(out, 0, static_cast<size_t>(nBufferFrames) * channels * sizeof(float));
        return 0;
    }

    self->_synth->readData(self->_leftBuffer.data(), self->_rightBuffer.data(), nBufferFrames);
    if (channels == 1)
    {
        for (unsigned int i = 0; i < nBufferFrames; ++i)
            out[i] = 0.5f * (self->_leftBuffer[i] + self->_rightBuffer[i]);
    }
    else
    {
        for (unsigned int i = 0; i < nBufferFrames; ++i)
        {
            out[i * channels] = self->_leftBuffer[i];
            out[i * channels + 1] = self->_rightBuffer[i];
            for (uint32_t ch = 2; ch < channels; ++ch)
                out[i * channels + ch] = 0.0f;
        }
    }
    return 0;
}
