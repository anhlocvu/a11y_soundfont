#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cmath>
#include <memory>
#include <vector>

#include "isynthsoundfont.h"
#include "synthcore.h"
#include "synthcoreconfig.h"

namespace
{
class MockSample final : public ISynthSample
{
public:
    MockSample()
    {
        // Generate 1 second of 440 Hz sine wave at 44100 Hz
        constexpr uint32_t kRate = 44100;
        _pcm16.resize(kRate);
        _pcm24.resize(kRate, 0);
        for (uint32_t i = 0; i < kRate; ++i)
        {
            const double sample = std::sin(2.0 * 3.14159265358979323846 * 440.0 * i / kRate);
            _pcm16[i] = static_cast<int16_t>(sample * 20000.0);
        }
    }

    bool loadData() override { return true; }
    void getData(uint32_t &length, int16_t *&data16, uint8_t *&data24, bool getCopy) override
    {
        length = static_cast<uint32_t>(_pcm16.size());
        if (getCopy)
        {
            data16 = new int16_t[length];
            data24 = new uint8_t[length];
            std::copy(_pcm16.begin(), _pcm16.end(), data16);
            std::copy(_pcm24.begin(), _pcm24.end(), data24);
        }
        else
        {
            data16 = _pcm16.data();
            data24 = _pcm24.data();
        }
    }
    float getPeak() override { return 20000.0f / 32768.0f; }
    uint32_t getSampleRate() override { return 44100; }
    uint32_t getLength() override { return static_cast<uint32_t>(_pcm16.size()); }
    uint32_t getLoopStart() override { return 0; }
    uint32_t getLoopEnd() override { return 0; }
    uint32_t getRootKey() override { return 69; } // A4
    int32_t getPitchCorrection() override { return 0; }
    SFSampleLink getSampleType() override { return monoSample; }
    int getLinkedSampleIndex() override { return -1; }

private:
    std::vector<int16_t> _pcm16;
    std::vector<uint8_t> _pcm24;
};

class MockZone final : public ISynthZone
{
public:
    MockZone()
    {
        std::fill(std::begin(_set), std::end(_set), false);
        std::fill(std::begin(_vals), std::end(_vals), AttributeValue{});
        _set[champ_keyRange] = true;
        _vals[champ_keyRange].rValue = {0, 127};
        _set[champ_velRange] = true;
        _vals[champ_velRange].rValue = {0, 127};
        _set[champ_sampleID] = true;
        _vals[champ_sampleID].wValue = 0;
    }

    bool *getAttributeSet() override { return _set; }
    AttributeValue *getAttributeValues() override { return _vals; }
    bool isPlayable() override { return true; }
    int getModulatorCount() override { return 0; }
    ModulatorData *getModulatorData(int /*position*/) override { return nullptr; }

private:
    bool _set[champ_endOper];
    AttributeValue _vals[champ_endOper];
};

class MockInstPrst final : public ISynthInstPrst
{
public:
    explicit MockInstPrst(int index) : _index(index) {}
    int getIndex() override { return _index; }
    bool isPlayable() override { return true; }
    bool isAlwaysPlayed() override { return false; }
    int getPresetNumber() override { return 0; }
    int getBankNumber() override { return 0; }
    ISynthZone *getGlobalZone() override { return &_global; }
    int getZoneCount() override { return 1; }
    ISynthZone *getZone(int /*position*/) override { return &_zone; }

private:
    int _index;
    MockZone _global;
    MockZone _zone;
};

class MockSoundfont final : public ISynthSoundfont
{
public:
    MockSoundfont() : _inst(0), _prst(0) {}
    ISynthSample *getSynthSample(int index) override { return index == 0 ? &_sample : nullptr; }
    ISynthInstPrst *getSynthInstrument(int index) override { return index == 0 ? &_inst : nullptr; }
    ISynthInstPrst *getSynthPreset(int index) override { return index == 0 ? &_prst : nullptr; }
    int getInstrumentCount() override { return 1; }
    ISynthInstPrst *getInstrumentAt(int pos) override { return pos == 0 ? &_inst : nullptr; }
    int getPresetCount() override { return 1; }
    ISynthInstPrst *getPresetAt(int pos) override { return pos == 0 ? &_prst : nullptr; }
    ISynthZone *getDefaultModulators() override { return nullptr; }

private:
    MockSample _sample;
    MockInstPrst _inst;
    MockInstPrst _prst;
};

class MockSoundfonts final : public ISynthSoundfonts
{
public:
    ISynthSoundfont *getSynthSoundfont(int index) override { return index == 0 ? &_sf : nullptr; }
private:
    MockSoundfont _sf;
};
} // namespace

TEST_CASE("SynthCore renders non-zero audio for a triggered note and stops cleanly")
{
    SynthCore::prepareTables();
    MockSoundfonts soundfonts;
    SynthCore synth(&soundfonts);
    SynthCoreConfig cfg{};
    synth.configure(cfg);
    synth.setSampleRate(44100);
    synth.setMaxBlockSize(256);

    const int token = synth.playSample(0, 0, -1, 69, 100);
    CHECK(token >= 0);

    std::vector<float> left(256, 0.0f);
    std::vector<float> right(256, 0.0f);
    synth.render(left.data(), right.data(), 256);

    double energy = 0.0;
    for (size_t i = 0; i < 256; ++i)
    {
        CHECK(std::isfinite(left[i]));
        CHECK(std::isfinite(right[i]));
        energy += static_cast<double>(left[i]) * left[i] + static_cast<double>(right[i]) * right[i];
    }
    CHECK(energy > 0.0);

    synth.stop(true, true);
}
