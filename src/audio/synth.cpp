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

#include "synth.h"
#include "enginevoiceparameters.h"
#include "fastmaths.h"
#include "instprst.h"
#include "soundfont.h"
#include "soundfonts.h"
#include "synthmath.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <thread>

Synth::Synth(Soundfonts * soundfonts, std::recursive_mutex * soundfontMutex) :
    _soundfonts(soundfonts),
    _soundfontMutex(soundfontMutex),
    _core(soundfonts, this),
    _sampleRate(48000),
    _bufferSize(512),
    _requestedThreadCount(1),
    _pendingPos(0),
    _pendingAvail(0),
    _calibration(48000),
    _filePlayer(48000)
{
    SynthCore::prepareTables();
    _core.setMidiValues(&_defaultMidiProcessor);
    _core.configure(SynthCoreConfig{});
    _core.setRealTime(true);
    _core.setClipping(true);
    setSampleRateAndBufferSize(48000, 512);
    setThreadCount(0);
}

Synth::~Synth()
{
    stop(true, true);
    stopRecording();
    for (auto &eng : _engines)
        eng->stop();
    _engines.clear();
}

void Synth::configure(const SynthCoreConfig &config)
{
    _core.configure(EngineVoiceParameters::clampConfig(config));
}

void Synth::setSampleRateAndBufferSize(uint32_t sampleRate, uint32_t maxBlockSize)
{
    std::lock_guard<std::mutex> lock(_renderMutex);
    if (sampleRate == 0)
        sampleRate = 48000;
    if (maxBlockSize == 0)
        maxBlockSize = 512;

    _sampleRate = sampleRate;
    _bufferSize = maxBlockSize;

    const uint32_t chunkLen = SynthMath::roundToChunks(std::max<uint32_t>(maxBlockSize, 512u));
    _core.setSampleRate(sampleRate);
    _core.setMaxBlockSize(chunkLen, false);

    _combinedBuses.reserve(chunkLen, false);
    _renderL.assign(chunkLen, 0.0f);
    _renderR.assign(chunkLen, 0.0f);
    _pendingPos = 0;
    _pendingAvail = 0;

    for (auto &eng : _engines)
        eng->reserve(chunkLen);

    _calibration.setSampleRate(sampleRate);
    _filePlayer.setSampleRate(sampleRate);
}

void Synth::setMidiValues(IMidiValues * midiValues)
{
    _core.setMidiValues(midiValues != nullptr ? midiValues : &_defaultMidiProcessor);
}

void Synth::setThreadCount(int threadCount)
{
    std::lock_guard<std::mutex> lock(_renderMutex);
    _requestedThreadCount = threadCount;
    int resolved = threadCount;
    if (resolved <= 0)
    {
        const unsigned int hw = std::thread::hardware_concurrency();
        resolved = static_cast<int>(std::clamp<unsigned int>(hw > 0 ? hw : 1, 1u, 4u));
    }
    rebuildEngines(resolved);
}

void Synth::rebuildEngines(int threadCount)
{
    for (auto &eng : _engines)
        eng->stop();
    _engines.clear();

    const int workers = std::clamp(threadCount, 1, 8);
    _pendingPos = 0;
    _pendingAvail = 0;
    _core.getVoiceList()->setThreadCount(workers);
    if (workers > 1)
    {
        const uint32_t chunkLen = SynthMath::roundToChunks(std::max<uint32_t>(_bufferSize, 512u));
        for (int i = 0; i < workers; ++i)
        {
            auto eng = std::make_unique<SoundEngine>(_core.getVoiceList());
            eng->reserve(chunkLen);
            eng->start();
            _engines.push_back(std::move(eng));
        }
    }
}

void Synth::setMidiTarget(const EltID &id)
{
    std::lock_guard<std::mutex> lock(_targetMutex);
    _midiTarget = id;
}

int Synth::play(EltID id, int channel, int key, int velocity)
{
    if (_soundfontMutex != nullptr)
    {
        std::lock_guard<std::recursive_mutex> lock(*_soundfontMutex);
        switch (id.typeElement)
        {
        case elementSmpl:
            return _core.playSample(id.indexSf2, id.indexElt, channel, key, velocity);
        case elementInst:
        case elementInstSmpl:
        case elementInstGen:
        case elementInstMod:
        case elementInstSmplGen:
        case elementInstSmplMod:
            _core.playInstrument(id.indexSf2, id.indexElt, channel, key, velocity);
            return -1;
        case elementPrst:
        case elementPrstInst:
        case elementPrstGen:
        case elementPrstMod:
        case elementPrstInstGen:
        case elementPrstInstMod:
            _core.playPreset(id.indexSf2, id.indexElt, channel, key, velocity);
            return -1;
        default:
            return -1;
        }
    }
    return -1;
}

void Synth::releaseVoices(int sf2Id, int presetId, int channel, int key, bool fast)
{
    _core.releaseVoices(sf2Id, presetId, channel, key, fast);
}

void Synth::stop(bool allChannels, bool fast)
{
    _core.stop(allChannels, fast);
}

void Synth::stopImmediate()
{
    std::lock_guard<std::mutex> lock(_renderMutex);
    _core.stopImmediate();
    _pendingPos = 0;
    _pendingAvail = 0;
}

bool Synth::hasVoices(int sf2Id)
{
    return _core.hasVoices(sf2Id);
}

bool Synth::isAuditionPlaying() const
{
    return _core.hasActiveAudition();
}

uint64_t Synth::auditionStateEpoch() const
{
    return _core.auditionStateEpoch();
}

void Synth::setSampleGain(double gainDb) { _core.setSampleGain(gainDb); }
void Synth::setStereo(bool isStereoEnabled) { _core.setStereo(isStereoEnabled); }
void Synth::setLoopEnabled(bool isEnabled) { _core.setLoopEnabled(isEnabled); }
void Synth::setStartLoop(uint32_t startLoop, bool withLinkedSample) { _core.setStartLoop(startLoop, withLinkedSample); }
void Synth::setEndLoop(uint32_t endLoop, bool withLinkedSample) { _core.setEndLoop(endLoop, withLinkedSample); }
void Synth::setPitchCorrection(int16_t correction, bool withLinkedSample) { _core.setPitchCorrection(correction, withLinkedSample); }
void Synth::setChannelGain(int channel, float gainDb) { _core.setChannelGain(channel, gainDb); }

void Synth::activateCalibration(bool enabled, int key, double referenceHz)
{
    std::lock_guard<std::mutex> lock(_renderMutex);
    _calibration.setPitch(key, referenceHz);
    if (enabled)
        _calibration.on();
    else
        _calibration.off();
}

bool Synth::playAudioFile(const std::string &utf8FilePath, std::string * errorOut)
{
    return _filePlayer.play(utf8FilePath, errorOut);
}

void Synth::stopAudioFile()
{
    _filePlayer.stop();
}

bool Synth::startRecording(const std::string &utf8FilePath, std::string * errorOut)
{
    uint32_t sr = 48000;
    {
        std::lock_guard<std::mutex> lock(_renderMutex);
        sr = _sampleRate;
    }
    return _recorder.startRecord(utf8FilePath, sr, errorOut);
}

void Synth::pauseRecording(bool paused)
{
    _recorder.pause(paused);
}

void Synth::stopRecording()
{
    _recorder.endRecord();
}

void Synth::readData(float * dataL, float * dataR, uint32_t len)
{
    if (len == 0 || dataL == nullptr || dataR == nullptr)
        return;

    std::lock_guard<std::mutex> lock(_renderMutex);

    if (_engines.size() <= 1)
    {
        _core.render(dataL, dataR, len);
    }
    else
    {
        uint32_t remaining = len;
        uint32_t outOffset = 0;
        while (remaining > 0)
        {
            if (_pendingAvail == 0)
            {
                const uint32_t chunkLen = std::min<uint32_t>(
                    SynthMath::roundToChunks(remaining),
                    _combinedBuses.capacity());
                renderMultiThreadChunks(chunkLen, _renderL.data(), _renderR.data());
                _pendingPos = 0;
                _pendingAvail = chunkLen;
            }
            const uint32_t take = std::min(remaining, _pendingAvail);
            std::memcpy(dataL + outOffset, _renderL.data() + _pendingPos, take * sizeof(float));
            std::memcpy(dataR + outOffset, _renderR.data() + _pendingPos, take * sizeof(float));
            outOffset += take;
            remaining -= take;
            _pendingPos += take;
            _pendingAvail -= take;
        }
    }

    _calibration.addData(dataL, dataR, len);
    _filePlayer.addData(dataL, dataR, len);

    if (_recorder.isRecording())
        _recorder.addData(dataL, dataR, len);
}

void Synth::renderMultiThreadChunks(uint32_t chunkLen, float * outL, float * outR)
{
    VoiceList * voiceList = _core.getVoiceList();
    const uint64_t prePrepEpoch = _core.beginAudioAuditionSync();
    voiceList->prepareComputation();
    _core.endAudioAuditionSync(prePrepEpoch);

    const auto start = std::chrono::steady_clock::now();
    for (auto &eng : _engines)
        eng->beginCompute(chunkLen);
    for (auto &eng : _engines)
        eng->waitDone();
    const auto voicesDone = std::chrono::steady_clock::now();

    _combinedBuses.clear(chunkLen);
    uint32_t totalVoices = 0;
    bool first = true;
    for (auto &eng : _engines)
    {
        totalVoices += eng->lastVoiceCount();
        if (first)
        {
            eng->buses().copyTo(_combinedBuses, chunkLen);
            first = false;
        }
        else
        {
            eng->buses().addTo(_combinedBuses, chunkLen);
        }
    }

    _core.applyEffects(outL, outR, _combinedBuses, chunkLen);
    FastMaths::clamp(outL, chunkLen);
    FastMaths::clamp(outR, chunkLen);

    const uint32_t chunkCount = chunkLen >> COMPUTATION_CHUNK_SHIFT;
    voiceList->addComputationTime(
        std::chrono::duration<double>(voicesDone - start).count(),
        totalVoices * chunkCount,
        std::chrono::duration<double>(std::chrono::steady_clock::now() - voicesDone).count(),
        chunkCount);
}

bool Synth::processKey(int channel, int key, int vel)
{
    if (vel <= 0)
    {
        releaseVoices(-1, -1, channel, key, false);
        return true;
    }

    EltID target(elementUnknown);
    {
        std::lock_guard<std::mutex> lock(_targetMutex);
        target = _midiTarget;
    }
    if (target.typeElement == elementUnknown && _soundfonts != nullptr && _soundfontMutex != nullptr)
    {
        std::lock_guard<std::recursive_mutex> lock(*_soundfontMutex);
        for (int sf2Id : _soundfonts->getSoundfontIds())
        {
            Soundfont * sf = _soundfonts->getSoundfont(sf2Id);
            if (sf != nullptr && sf->getPresets().positionCount() > 0)
            {
                InstPrst * prst = sf->getPresets().atPosition(0);
                if (prst != nullptr && !prst->isHidden())
                {
                    target = prst->getId();
                    break;
                }
            }
        }
    }
    if (target.typeElement != elementUnknown)
    {
        play(target, channel, key, vel);
        return true;
    }
    return false;
}

bool Synth::processPolyPressureChanged(int channel, int key, int pressure)
{
    _core.processPolyPressureChanged(channel, key, pressure);
    return false;
}

bool Synth::processMonoPressureChanged(int channel, int value)
{
    _core.processMonoPressureChanged(channel, value);
    return false;
}

bool Synth::processControllerChanged(int channel, int num, int value)
{
    _core.processControllerChanged(channel, num, value);
    return false;
}

bool Synth::processBendChanged(int channel, float value)
{
    _core.processBendChanged(channel, value);
    return false;
}

bool Synth::processProgramChanged(int /*channel*/, uint16_t bank, uint8_t preset)
{
    if (_soundfonts == nullptr || _soundfontMutex == nullptr)
        return false;
    std::lock_guard<std::recursive_mutex> lock(*_soundfontMutex);
    for (int sf2Id : _soundfonts->getSoundfontIds())
    {
        Soundfont * sf = _soundfonts->getSoundfont(sf2Id);
        if (sf == nullptr)
            continue;
        const auto &prsts = sf->getPresets();
        for (int i = 0; i < prsts.positionCount(); ++i)
        {
            InstPrst * p = prsts.atPosition(i);
            if (p != nullptr && !p->isHidden() &&
                p->getExtraField(champ_wBank) == bank &&
                p->getExtraField(champ_wPreset) == preset)
            {
                setMidiTarget(p->getId());
                return true;
            }
        }
    }
    return false;
}

bool Synth::processRPNChanged(int channel, int parameter, int value, bool isRegistered, int trigger)
{
    _core.processRPNChanged(channel, parameter, value, isRegistered, trigger);
    return false;
}

void Synth::onSamplePositionChanged(uint32_t position)
{
    std::function<void(uint32_t)> cb;
    {
        std::lock_guard<std::mutex> lock(_callbackMutex);
        cb = _onSamplePos;
    }
    if (cb)
        cb(position);
}

void Synth::onSampleReadFinished(int token)
{
    std::function<void(int)> cb;
    {
        std::lock_guard<std::mutex> lock(_callbackMutex);
        cb = _onSampleFinished;
    }
    if (cb)
        cb(token);
}

void Synth::setSamplePositionCallback(std::function<void(uint32_t)> cb)
{
    std::lock_guard<std::mutex> lock(_callbackMutex);
    _onSamplePos = std::move(cb);
}

void Synth::setSampleFinishedCallback(std::function<void(int)> cb)
{
    std::lock_guard<std::mutex> lock(_callbackMutex);
    _onSampleFinished = std::move(cb);
}
