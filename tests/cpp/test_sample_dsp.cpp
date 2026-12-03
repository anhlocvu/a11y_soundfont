#include "doctest.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "sample/gaincurve.h"
#include "sample/samplereader.h"
#include "sample/samplereaderfactory.h"
#include "sample/sampleutils.h"
#include "sample/samplewriterwav.h"
#include "sample/sound.h"
#include "sample/soundanalyzer.h"
#include "utils.h"

namespace
{
std::vector<float> makeSineWave(double freqHz, uint32_t sampleRate, uint32_t length, float amplitude = 0.5f)
{
    std::vector<float> out(length, 0.0f);
    constexpr double kTwoPi = 6.28318530717958647692;
    for (uint32_t i = 0; i < length; ++i)
        out[i] = amplitude * static_cast<float>(std::sin(kTwoPi * freqHz * i / sampleRate));
    return out;
}
} // namespace

TEST_CASE("SampleUtils int24/float conversion, normalization, and pitch helpers")
{
    Utils::prepareStaticVariables();

    const std::vector<float> input = makeSineWave(440.0, 44100, 4410, 0.5f);
    int16_t *pcm16 = nullptr;
    uint8_t *pcm24 = nullptr;
    SampleUtils::floatToInt24(input, pcm16, pcm24);
    REQUIRE(pcm16 != nullptr);

    const std::vector<float> roundTrip = SampleUtils::int24ToFloat(pcm16, pcm24, static_cast<uint32_t>(input.size()));
    delete[] pcm16;
    delete[] pcm24;

    REQUIRE(roundTrip.size() == input.size());
    double maxErr = 0.0;
    for (size_t i = 0; i < input.size(); ++i)
        maxErr = std::max(maxErr, std::abs(static_cast<double>(roundTrip[i] - input[i])));
    CHECK(maxErr < 1e-4);

    float dbDelta = 0.0f;
    const std::vector<float> normalized = SampleUtils::normalize(input, 0.9f, dbDelta);
    CHECK(SampleUtils::peak(normalized.data(), static_cast<uint32_t>(normalized.size())) == doctest::Approx(0.9f).epsilon(0.01));
    CHECK(dbDelta > 4.0f);

    int closestKey = -1;
    int correction = 0;
    SampleUtils::toKeyAndCorrection(SampleUtils::frequencyToKey(440.0), closestKey, correction);
    CHECK(closestKey == 69);
    CHECK(correction == 0);
}

TEST_CASE("SampleUtils trimming and fade-out preserve signal boundaries")
{
    std::vector<float> padded(1000, 0.0f);
    const std::vector<float> tone = makeSineWave(440.0, 44100, 2000, 0.6f);
    padded.insert(padded.end(), tone.begin(), tone.end());

    const uint32_t trimPos = SampleUtils::findTrimStart(padded, 44100, false, -40.0);
    CHECK(trimPos > 0);
    CHECK(trimPos <= 1050);

    std::vector<float> trimmed = SampleUtils::trimStart(padded, trimPos);
    CHECK(trimmed.size() == padded.size() - trimPos);
    SampleUtils::fadeOut(trimmed, static_cast<uint32_t>(trimmed.size() - 200), 200);
    CHECK(std::abs(trimmed.back()) < 0.01f);
}

TEST_CASE("GainCurve applies frequency gain cleanly")
{
    const std::vector<float> tone = makeSineWave(440.0, 44100, 8820, 0.4f);
    GainCurve curve(GainCurve::MODE_GAIN, false, {{100.0, 0.0}, {1000.0, -6.0}});
    double peakBefore = 0.0;
    double peakAfter = 0.0;
    const std::vector<float> filtered = curve.apply(tone, 44100.0, 440.0, 0, 0, &peakBefore, &peakAfter);
    CHECK(filtered.size() == tone.size());
    CHECK(peakBefore == doctest::Approx(0.4).epsilon(0.02));
    CHECK(peakAfter < peakBefore);
}

TEST_CASE("SampleWriterWav round-trips PCM audio and loop metadata through SampleReaderFactory")
{
    const std::filesystem::path tmpWav = std::filesystem::temp_directory_path() / "a11y_sf_test_roundtrip.wav";
    std::filesystem::remove(tmpWav);

    const uint32_t sampleRate = 44100;
    // Exact integer cycles at 441 Hz -> 100 samples/cycle -> clean loop
    const std::vector<float> sine = makeSineWave(441.0, sampleRate, 4410, 0.5f);

    Sound sound;
    AttributeValue val{};
    val.dwValue = sampleRate;
    sound.set(champ_dwSampleRate, val);
    val.wValue = 16;
    sound.set(champ_bpsFile, val);
    val.wValue = 1;
    sound.set(champ_wChannels, val);
    val.bValue = 69;
    sound.set(champ_byOriginalPitch, val);
    val.cValue = 0;
    sound.set(champ_chPitchCorrection, val);
    val.dwValue = 100;
    sound.set(champ_dwStartLoop, val);
    val.dwValue = 4100;
    sound.set(champ_dwEndLoop, val);
    sound.setDataFloat(sine);

    CHECK(sound.getPeak() == doctest::Approx(0.5f).epsilon(0.02));
    CHECK_FALSE(sound.getDataHash().empty());

    SampleWriterWav writer(Utils::pathToUtf8(tmpWav));
    writer.write(&sound);
    REQUIRE(std::filesystem::exists(tmpWav));

    Sound reloaded;
    reloaded.setFileName(Utils::pathToUtf8(tmpWav), false);
    CHECK(reloaded.getUInt32(champ_dwSampleRate) == sampleRate);
    CHECK(reloaded.getUInt32(champ_dwLength) == 4410);
    CHECK(reloaded.getUInt32(champ_dwStartLoop) == 100);
    CHECK(reloaded.getUInt32(champ_dwEndLoop) == 4100);
    CHECK(reloaded.getUInt32(champ_byOriginalPitch) == 69);

    std::filesystem::remove(tmpWav);
}

TEST_CASE("SoundAnalyzer estimates fundamental pitch, loudness, and loop correlation")
{
    const uint32_t sampleRate = 44100;
    // 1.0 s of 441 Hz sine wave (100 samples/period); loop across 4000..44000 (400 exact periods)
    const std::vector<float> sine = makeSineWave(441.0, sampleRate, 44100, 0.5f);

    SoundAnalyzer analyzer(sine, sampleRate, 4000, 44000, 441.0);
    CHECK(analyzer.isLooped());
    CHECK(analyzer.getFundamental() == doctest::Approx(441.0).epsilon(0.5));
    CHECK(analyzer.getLoopCorrelation() > 0.95);
    CHECK(std::isfinite(analyzer.getSteadyLoudness()));

    const SoundAnalyzer::AnalysisSummary summary = analyzer.getSummary();
    CHECK(summary.durationSeconds == doctest::Approx(1.0).epsilon(0.01));
    CHECK(summary.fundamentalHz == doctest::Approx(441.0).epsilon(0.5));
    CHECK(summary.isLooped);
}
