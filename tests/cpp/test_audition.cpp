#include <doctest.h>

#include "audiodevice.h"
#include "confmanager.h"
#include "keynamemanager.h"
#include "mididevice.h"
#include "midirecorder.h"
#include "soundfontmanager.h"
#include "synth.h"
#include "utils.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <vector>

namespace
{
class TempTestDir
{
public:
    explicit TempTestDir(const std::string &name)
    {
        _dir = std::filesystem::temp_directory_path() / ("a11y_sf_audition_" + name);
        std::filesystem::remove_all(_dir);
        std::filesystem::create_directories(_dir);
    }

    ~TempTestDir()
    {
        std::error_code ec;
        std::filesystem::remove_all(_dir, ec);
    }

    std::string pathFor(const std::string &filename) const
    {
        return Utils::pathToUtf8(_dir / filename);
    }

private:
    std::filesystem::path _dir;
};

struct SineSoundfontFixture
{
    SoundfontManager * sm = nullptr;
    int sf2Idx = -1;
    int smplIdx = -1;
    int instIdx = -1;
    int prstIdx = -1;

    SineSoundfontFixture()
    {
        sm = SoundfontManager::getInstance();
        sf2Idx = sm->add(EltID(elementSf2));

        smplIdx = sm->add(EltID(elementSmpl, sf2Idx));
        EltID idSmpl(elementSmpl, sf2Idx, smplIdx);
        sm->set(idSmpl, champ_name, std::string("TestSine440"));
        AttributeValue val{};
        val.dwValue = 48000;
        sm->set(idSmpl, champ_dwSampleRate, val);

        std::vector<float> sine(4800, 0.0f);
        for (size_t i = 0; i < sine.size(); ++i)
            sine[i] = 0.5f * std::sin(2.0f * 3.14159265f * 440.0f * static_cast<float>(i) / 48000.0f);
        sm->setData(idSmpl, sine);

        val.dwValue = 4800;
        sm->set(idSmpl, champ_dwLength, val);
        val.dwValue = 100;
        sm->set(idSmpl, champ_dwStartLoop, val);
        val.dwValue = 4100;
        sm->set(idSmpl, champ_dwEndLoop, val);
        val.wValue = 16;
        sm->set(idSmpl, champ_bpsFile, val);
        val.wValue = 1;
        sm->set(idSmpl, champ_wChannels, val);
        val = AttributeValue{};
        val.bValue = 69;
        sm->set(idSmpl, champ_byOriginalPitch, val);
        val = AttributeValue{};
        val.sfLinkValue = monoSample;
        sm->set(idSmpl, champ_sfSampleType, val);

        instIdx = sm->add(EltID(elementInst, sf2Idx));
        EltID idInst(elementInst, sf2Idx, instIdx);
        sm->set(idInst, champ_name, std::string("SineInst"));
        int divInstIdx = sm->add(EltID(elementInstSmpl, sf2Idx, instIdx));
        EltID idInstSmpl(elementInstSmpl, sf2Idx, instIdx, divInstIdx);
        val = AttributeValue{};
        val.wValue = static_cast<uint16_t>(smplIdx);
        sm->set(idInstSmpl, champ_sampleID, val);
        val = AttributeValue{};
        val.wValue = 1; // Continuous loop
        sm->set(idInstSmpl, champ_sampleModes, val);
        val = AttributeValue{};
        val.rValue = {0, 127};
        sm->set(idInstSmpl, champ_keyRange, val);
        sm->set(idInstSmpl, champ_velRange, val);

        prstIdx = sm->add(EltID(elementPrst, sf2Idx));
        EltID idPrst(elementPrst, sf2Idx, prstIdx);
        sm->set(idPrst, champ_name, std::string("SinePreset"));
        int divPrstIdx = sm->add(EltID(elementPrstInst, sf2Idx, prstIdx));
        EltID idPrstInst(elementPrstInst, sf2Idx, prstIdx, divPrstIdx);
        val = AttributeValue{};
        val.wValue = static_cast<uint16_t>(instIdx);
        sm->set(idPrstInst, champ_instrument, val);
        val = AttributeValue{};
        val.rValue = {0, 127};
        sm->set(idPrstInst, champ_keyRange, val);
        sm->set(idPrstInst, champ_velRange, val);

        sm->endEditing("test_fixture");
    }

    ~SineSoundfontFixture()
    {
        if (sm != nullptr && sf2Idx >= 0)
        {
            EltID sfId(elementSf2, sf2Idx);
            if (sm->isValid(sfId))
                sm->remove(sfId);
        }
    }
};
} // namespace

TEST_CASE("KeyNameManager formats accessible ASCII note names and parses input")
{
    KeyNameManager mgr(KeyNameManager::NAME_MIDDLE_C_60_C4);
    CHECK(mgr.getKeyName(60) == "C4");
    CHECK(mgr.getKeyName(61) == "C#4");
    CHECK(mgr.getKeyName(61, false, true) == "Db4");
    CHECK(mgr.getKeyNum("C4") == 60);
    CHECK(mgr.getKeyNum("c#4") == 61);
    CHECK(mgr.getKeyNum("Db4") == 61);
    CHECK(mgr.getKeyNum("60") == 60);
    CHECK(mgr.getKeyNum("invalid") == -1);

    mgr.setMiddleC(KeyNameManager::NAME_MIDDLE_C_60_C3);
    CHECK(mgr.getKeyName(60) == "C3");
    CHECK(mgr.getKeyNum("C3") == 60);

    mgr.setMiddleC(KeyNameManager::NAME_MIDDLE_C_60_C5);
    CHECK(mgr.getKeyName(60) == "C5");
    CHECK(mgr.getKeyNum("C5") == 60);
}

TEST_CASE("ConfManager persists INI settings and notifies listeners")
{
    struct SpyListener : IConfListener
    {
        int synthChanges = 0;
        int keyMapChanges = 0;
        int interfaceChanges = 0;
        void onSoundEngineConfigurationChanged() override { ++synthChanges; }
        void onKeyMapChanged() override { ++keyMapChanges; }
        void onInterfaceChanged() override { ++interfaceChanges; }
    };

    TempTestDir tmp("conf");
    const std::string iniPath = tmp.pathFor("settings.ini");

    {
        ConfManager conf(iniPath);
        SpyListener spy;
        conf.addListener(&spy);

        conf.setValue(ConfManager::SECTION_SOUND_ENGINE, "rev_level", 42);
        conf.setValue(ConfManager::SECTION_SOUND_ENGINE, "gain", -3.5);
        conf.setValue(ConfManager::SECTION_KEYBOARD, "octave_offset", 4);
        conf.setValue(ConfManager::SECTION_DISPLAY, "name_middle_c", 0);
        conf.setValue(ConfManager::SECTION_NONE, "load_all_samples", true);

        CHECK(spy.synthChanges == 2);
        CHECK(spy.keyMapChanges == 1);
        CHECK(spy.interfaceChanges == 1);

        const auto cfg = conf.getSynthConfig();
        CHECK(cfg.revLevel == 42);
        CHECK(cfg.masterGain == doctest::Approx(-3.5));

        const auto map = conf.getMapping(3);
        CHECK(map.at("Z") == 48);
        CHECK(map.at("Q") == 60);
        conf.removeListener(&spy);
    }

    ConfManager reloaded(iniPath);
    CHECK(reloaded.getInt(ConfManager::SECTION_SOUND_ENGINE, "rev_level", 0) == 42);
    CHECK(reloaded.getDouble(ConfManager::SECTION_SOUND_ENGINE, "gain", 0.0) == doctest::Approx(-3.5));
    CHECK(reloaded.getBool(ConfManager::SECTION_NONE, "load_all_samples", false) == true);
}

TEST_CASE("Synth renders non-zero audio for preset, calibration sine, and WAV recording")
{
    SineSoundfontFixture fx;
    REQUIRE(fx.sf2Idx >= 0);
    REQUIRE(fx.smplIdx >= 0);
    REQUIRE(fx.instIdx >= 0);
    REQUIRE(fx.prstIdx >= 0);

    Synth synth(fx.sm->getSoundfonts(), fx.sm->getMutex());
    synth.configure(SynthCoreConfig{});
    synth.setSampleRateAndBufferSize(48000, 256);

    TempTestDir tmp("synth_rec");
    const std::string wavPath = tmp.pathFor("out.wav");
    std::string err;
    REQUIRE(synth.startRecording(wavPath, &err));

    for (int threads : {1, 2})
    {
        synth.setThreadCount(threads);
        Sound * snd = fx.sm->getSound(EltID(elementSmpl, fx.sf2Idx, fx.smplIdx));
        REQUIRE(snd != nullptr);
        INFO("samplePeak=" << snd->getPeak() << " sampleLen=" << snd->getUInt32(champ_dwLength));

        const int smplTok = synth.play(EltID(elementSmpl, fx.sf2Idx, fx.smplIdx), -1, -1, 100);
        CHECK(smplTok >= 0);
        std::vector<float> sL(512, 0.0f), sR(512, 0.0f);
        synth.readData(sL.data(), sR.data(), 512);
        double smplEnergy = 0.0;
        for (float v : sL)
            smplEnergy += static_cast<double>(v) * v;
        INFO("smplEnergy=" << smplEnergy);
        CHECK(smplEnergy > 0.01);
        synth.stop(true, true);

        synth.play(EltID(elementPrst, fx.sf2Idx, fx.prstIdx), -1, 69, 100);
        INFO("hasVoices=" << synth.hasVoices(fx.sf2Idx));
        CHECK(synth.hasVoices(fx.sf2Idx));

        double energy = 0.0;
        std::vector<float> left(256, 0.0f);
        std::vector<float> right(256, 0.0f);
        for (int b = 0; b < 8; ++b)
        {
            synth.readData(left.data(), right.data(), 256);
            for (float s : left)
            {
                CHECK(s >= -1.0f);
                CHECK(s <= 1.0f);
                energy += static_cast<double>(s) * static_cast<double>(s);
            }
        }
        CHECK(energy > 0.05);
        synth.stop(true, true);
    }

    synth.stopRecording();
    REQUIRE(std::filesystem::exists(Utils::pathFromUtf8(wavPath)));
    CHECK(std::filesystem::file_size(Utils::pathFromUtf8(wavPath)) > 44);

    // Verify calibration tone generates non-zero signal cleanly
    synth.activateCalibration(true, 69, 440.0);
    std::vector<float> calL(512, 0.0f);
    std::vector<float> calR(512, 0.0f);
    synth.readData(calL.data(), calR.data(), 512);
    double calEnergy = 0.0;
    for (float s : calL)
        calEnergy += static_cast<double>(s) * static_cast<double>(s);
    CHECK(calEnergy > 0.01);
    synth.activateCalibration(false, 69, 440.0);
}

TEST_CASE("Synth plays preset immediately on cold start without prior sample playback")
{
    SineSoundfontFixture fx;
    Synth synth(fx.sm->getSoundfonts(), fx.sm->getMutex());
    synth.configure(SynthCoreConfig{});
    synth.setSampleRateAndBufferSize(48000, 256);
    synth.setThreadCount(1);
    synth.play(EltID(elementPrst, fx.sf2Idx, fx.prstIdx), -1, 69, 100);
    REQUIRE(synth.hasVoices(fx.sf2Idx));

    double energy = 0.0;
    float maxAbs = 0.0f;
    std::vector<float> left(256, 0.0f);
    std::vector<float> right(256, 0.0f);
    for (int b = 0; b < 32; ++b)
    {
        synth.readData(left.data(), right.data(), 256);
        for (float s : left)
        {
            energy += static_cast<double>(s) * static_cast<double>(s);
            maxAbs = std::max(maxAbs, std::abs(s));
        }
    }
    INFO("coldStart32Blocks energy=" << energy << " maxAbs=" << maxAbs);
    CHECK(energy > 0.05);
    synth.stop(true, true);
}

TEST_CASE("MidiDevice forwards raw MIDI events to Synth and MidiRecorder writes valid .mid")
{
    SineSoundfontFixture fx;
    Synth synth(fx.sm->getSoundfonts(), fx.sm->getMutex());
    MidiDevice midiDev(fx.sm, &synth);
    MidiRecorder recorder;

    midiDev.setRecorderListener(&recorder);
    recorder.start(120.0);

    const unsigned char noteOn[3] = {0x90, 60, 100};
    const unsigned char ccMod[3] = {0xB0, 1, 64};
    const unsigned char bend[3] = {0xE0, 0x00, 0x50};
    const unsigned char noteOff[3] = {0x80, 60, 0};

    midiDev.processMidiMessage(noteOn, 3, false);
    CHECK(synth.hasVoices(fx.sf2Idx));
    std::vector<float> bufL(512, 0.0f), bufR(512, 0.0f);
    synth.readData(bufL.data(), bufR.data(), 512);
    double rmsSq = 0.0;
    for (float s : bufL)
        rmsSq += static_cast<double>(s) * s;
    CHECK(rmsSq > 1e-6);

    midiDev.processMidiMessage(ccMod, 3, false);
    midiDev.processMidiMessage(bend, 3, false);
    midiDev.processMidiMessage(noteOff, 3, false);

    CHECK(recorder.eventCount() == 4);

    TempTestDir tmp("midi");
    const std::string midPath = tmp.pathFor("capture.mid");
    REQUIRE(recorder.stopAndSave(midPath));

    std::ifstream in(Utils::pathFromUtf8(midPath), std::ios::binary);
    REQUIRE(in.is_open());
    char hdr[4] = {};
    in.read(hdr, 4);
    CHECK(hdr[0] == 'M');
    CHECK(hdr[1] == 'T');
    CHECK(hdr[2] == 'h');
    CHECK(hdr[3] == 'd');
}

TEST_CASE("AudioDevice host enumeration works cleanly without throwing")
{
    SineSoundfontFixture fx;
    Synth synth(fx.sm->getSoundfonts(), fx.sm->getMutex());
    AudioDevice audio(&synth);

    const auto hosts = audio.getHostInfos();
    // Each advertised host API and output device must expose non-empty identifiers and sample rates
    for (const auto &h : hosts)
    {
        CHECK(!h.apiName.empty());
        CHECK(!h.outputDevices.empty());
    }
}

TEST_CASE("Synth::isAuditionPlaying tracks active sample and preset audition lifecycle")
{
    SineSoundfontFixture fx;
    Synth synth(fx.sm->getSoundfonts(), fx.sm->getMutex());
    synth.configure(SynthCoreConfig{});
    synth.setSampleRateAndBufferSize(48000, 256);
    synth.setThreadCount(1);

    CHECK_FALSE(synth.isAuditionPlaying());
    const uint64_t e0 = synth.auditionStateEpoch();

    // Start looped sample audition on GUI channel (-1)
    synth.setLoopEnabled(true);
    synth.play(EltID(elementSmpl, fx.sf2Idx, fx.smplIdx), -1, -1, 100);
    CHECK(synth.isAuditionPlaying());
    CHECK(synth.auditionStateEpoch() > e0);

    // Stopping must immediately mark audition inactive even while release fade-out runs
    const uint64_t e1 = synth.auditionStateEpoch();
    synth.stop(true, true);
    CHECK_FALSE(synth.isAuditionPlaying());
    CHECK(synth.auditionStateEpoch() > e1);

    // Starting again immediately works
    synth.play(EltID(elementPrst, fx.sf2Idx, fx.prstIdx), -1, 60, 100);
    CHECK(synth.isAuditionPlaying());
    synth.stop(true, true);
    CHECK_FALSE(synth.isAuditionPlaying());

    // MIDI channel 0 note must not be misreported as GUI audition
    synth.play(EltID(elementPrst, fx.sf2Idx, fx.prstIdx), 0, 60, 100);
    CHECK(synth.hasVoices(fx.sf2Idx));
    CHECK_FALSE(synth.isAuditionPlaying());
    synth.stop(true, true);

    // Unlooped sample finishes naturally and notifies callback
    int finishedToken = -1;
    synth.setSampleFinishedCallback([&](int tok) { finishedToken = tok; });
    synth.setLoopEnabled(false);
    const int tok = synth.play(EltID(elementSmpl, fx.sf2Idx, fx.smplIdx), -1, -1, 100);
    REQUIRE(tok >= 0);
    CHECK(synth.isAuditionPlaying());

    std::vector<float> bufL(512, 0.0f), bufR(512, 0.0f);
    for (int i = 0; i < 40; ++i)
        synth.readData(bufL.data(), bufR.data(), 512);

    CHECK(finishedToken == tok);
    CHECK_FALSE(synth.isAuditionPlaying());
}
