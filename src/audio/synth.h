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

#ifndef SYNTH_H
#define SYNTH_H

#include "calibrationsinus.h"
#include "eltid.h"
#include "fileplayer.h"
#include "imidilistener.h"
#include "isynthlistener.h"
#include "midiprocessor.h"
#include "recorder.h"
#include "soundengine.h"
#include "synthbuses.h"
#include "synthcore.h"
#include "synthcoreconfig.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

class Soundfonts;

/// High-level editor synthesizer coordinating SynthCore, worker threads, calibration tone, file preview, and WAV recording.
class Synth : public ISynthListener, public IMidiListener
{
public:
    Synth(Soundfonts * soundfonts, std::recursive_mutex * soundfontMutex);
    ~Synth() override;

    void configure(const SynthCoreConfig &config);
    void setSampleRateAndBufferSize(uint32_t sampleRate, uint32_t maxBlockSize);
    uint32_t sampleRate() const { return _sampleRate; }
    uint32_t bufferSize() const { return _bufferSize; }

    void setMidiValues(IMidiValues * midiValues);
    void setThreadCount(int threadCount); // 0 = auto (hardware_concurrency clamped 1..4)

    // Trigger / release notes (channel -1 is UI keyboard/audition, 0..15 are MIDI channels)
    void setMidiTarget(const EltID &id);
    int play(EltID id, int channel, int key, int velocity);
    void releaseVoices(int sf2Id, int presetId, int channel, int key, bool fast = false);
    void stop(bool allChannels, bool fast = false);
    /// Synchronously halt and clear all active/pending voices under render lock before modifying or deleting soundfont data.
    void stopImmediate();
    bool hasVoices(int sf2Id);
    /// True if GUI audition voices (channel -1) are currently active (lock-free).
    bool isAuditionPlaying() const;
    /// Lock-free epoch incremented whenever GUI audition state changes.
    uint64_t auditionStateEpoch() const;

    // Sample preview options
    void setSampleGain(double gainDb);
    void setStereo(bool isStereoEnabled);
    void setLoopEnabled(bool isEnabled);
    void setStartLoop(uint32_t startLoop, bool withLinkedSample);
    void setEndLoop(uint32_t endLoop, bool withLinkedSample);
    void setPitchCorrection(int16_t correction, bool withLinkedSample);
    void setChannelGain(int channel, float gainDb);

    // Calibration sine & audio file playback
    void activateCalibration(bool enabled, int key = 69, double referenceHz = 440.0);
    bool playAudioFile(const std::string &utf8FilePath, std::string * errorOut = nullptr);
    void stopAudioFile();

    // Real-time WAV recording
    bool startRecording(const std::string &utf8FilePath, std::string * errorOut = nullptr);
    void pauseRecording(bool paused);
    void stopRecording();
    bool isRecording() const { return _recorder.isRecording(); }

    // Audio callback entry point
    void readData(float * dataL, float * dataR, uint32_t len);

    // IMidiListener forwarding to SynthCore
    bool processKey(int channel, int key, int vel) override;
    bool processPolyPressureChanged(int channel, int key, int pressure) override;
    bool processMonoPressureChanged(int channel, int value) override;
    bool processControllerChanged(int channel, int num, int value) override;
    bool processBendChanged(int channel, float value) override;
    bool processProgramChanged(int channel, uint16_t bank, uint8_t preset) override;
    bool processRPNChanged(int channel, int parameter, int value, bool isRegistered, int trigger) override;

    // ISynthListener callbacks
    void onSamplePositionChanged(uint32_t position) override;
    void onSampleReadFinished(int token) override;

    void setSamplePositionCallback(std::function<void(uint32_t)> cb);
    void setSampleFinishedCallback(std::function<void(int)> cb);

private:
    void rebuildEngines(int threadCount);
    void renderMultiThreadChunks(uint32_t chunkLen, float * outL, float * outR);

    Soundfonts * _soundfonts;
    std::recursive_mutex * _soundfontMutex;
    MidiProcessor _defaultMidiProcessor;
    SynthCore _core;

    uint32_t _sampleRate;
    uint32_t _bufferSize;
    int _requestedThreadCount;

    std::vector<std::unique_ptr<SoundEngine>> _engines;
    SynthBuses _combinedBuses;
    std::vector<float> _renderL;
    std::vector<float> _renderR;
    uint32_t _pendingPos;
    uint32_t _pendingAvail;
    std::mutex _renderMutex;

    CalibrationSinus _calibration;
    FilePlayer _filePlayer;
    Recorder _recorder;

    std::mutex _callbackMutex;
    std::function<void(uint32_t)> _onSamplePos;
    std::function<void(int)> _onSampleFinished;

    std::mutex _targetMutex;
    EltID _midiTarget{elementUnknown};
};

#endif // SYNTH_H
