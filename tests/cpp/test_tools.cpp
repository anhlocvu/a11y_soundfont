#include "doctest.h"
#include "soundfontmanager.h"
#include "sample/sampleutils.h"
#include "tools/toolregistry.h"
#include <cmath>
#include <vector>

namespace {

std::vector<float> makeSine(uint32_t length, double freqHz, uint32_t sampleRate, float amp = 0.5f) {
    std::vector<float> buf(length);
    for (uint32_t i = 0; i < length; ++i) {
        buf[i] = amp * static_cast<float>(std::sin(2.0 * 3.14159265358979 * freqHz * i / sampleRate));
    }
    return buf;
}

EltID addSample(SoundfontManager *sm, int sf2Idx, const std::string &name, const std::vector<float> &audio,
                uint32_t sampleRate = 44100, uint8_t pitch = 60) {
    EltID id(elementSmpl, sf2Idx);
    id.indexElt = sm->add(id);
    sm->set(id, champ_name, name);
    sm->setData(id, audio);
    AttributeValue val{};
    val.dwValue = sampleRate;
    sm->set(id, champ_dwSampleRate, val);
    val.bValue = pitch;
    sm->set(id, champ_byOriginalPitch, val);
    val.sfLinkValue = monoSample;
    sm->set(id, champ_sfSampleType, val);
    val.wValue = 0;
    sm->set(id, champ_wSampleLink, val);
    return id;
}

struct SoundfontGuard {
    SoundfontManager *sm = SoundfontManager::getInstance();
    int sf2Idx = -1;
    explicit SoundfontGuard(const std::string &name) {
        EltID id(elementSf2, -1);
        sf2Idx = sm->add(id);
        id.indexSf2 = sf2Idx;
        sm->set(id, champ_name, name);
    }
    ~SoundfontGuard() {
        if (sf2Idx >= 0) {
            int msg = 0;
            sm->remove(EltID(elementSf2, sf2Idx), &msg);
        }
    }
};

} // namespace

TEST_CASE("ToolRegistry filters tools cleanly by selection") {
    ToolRegistry reg;
    REQUIRE(reg.allTools().size() >= 18);

    IdList smplSel(EltID(elementSmpl, 0, 0));
    auto smplTools = reg.toolsForSelection(smplSel);
    CHECK(smplTools.size() >= 10);
    CHECK(reg.findById("auto_loop")->isCompatible(smplSel));
    CHECK_FALSE(reg.findById("auto_distribution")->isCompatible(smplSel));

    IdList instSel(EltID(elementInst, 0, 0));
    CHECK(reg.findById("auto_distribution")->isCompatible(instSel));
    CHECK(reg.findById("change_attenuation")->isCompatible(instSel));

    IdList sf2Sel(EltID(elementSf2, 0));
    CHECK(reg.findById("clean_unused")->isCompatible(sf2Sel));
    CHECK(reg.findById("preset_list")->isCompatible(sf2Sel));
}

TEST_CASE("Sample batch tools: trim, volume, auto_loop, crossfade, filter, transpose, stereo/mono") {
    SoundfontGuard sf("ToolsSampleTest");
    ToolRegistry reg;
    SoundfontManager *sm = sf.sm;

    SUBCASE("Trim leading and trailing silence") {
        std::vector<float> audio(22050, 0.0f);
        auto tone = makeSine(8820, 440.0, 44100, 0.6f);
        std::copy(tone.begin(), tone.end(), audio.begin() + 4410);
        EltID smpl = addSample(sm, sf.sf2Idx, "PaddedSine", audio);

        ToolParamValues params = ToolParamValues::defaultsFrom(reg.findById("trim")->parameters());
        ToolResult res = reg.runTool("trim", sm, IdList(smpl), params);
        CHECK(res.success);
        CHECK(res.modified);
        CHECK(sm->getDataFloat(smpl).size() < audio.size());
    }

    SUBCASE("Change volume normalize and add dB + undo") {
        EltID smpl = addSample(sm, sf.sf2Idx, "QuietSine", makeSine(4000, 440.0, 44100, 0.2f));
        sm->endEditing("fixture");

        ToolParamValues p;
        p.setChoice("mode", 2); // Normalize
        p.setDouble("normalize_percent", 80.0);
        ToolResult res = reg.runTool("change_volume", sm, IdList(smpl), p);
        CHECK(res.success);
        auto boosted = sm->getDataFloat(smpl);
        float peak = SampleUtils::peak(boosted.data(), static_cast<uint32_t>(boosted.size()));
        CHECK(peak == doctest::Approx(0.8f).epsilon(0.02));

        // Undo restores original amplitude
        sm->undo(sf.sf2Idx);
        auto undone = sm->getDataFloat(smpl);
        float undonePeak = SampleUtils::peak(undone.data(), static_cast<uint32_t>(undone.size()));
        CHECK(undonePeak == doctest::Approx(0.2f).epsilon(0.02));
    }

    SUBCASE("Auto loop, loop crossfade, transpose sample, frequency filter") {
        EltID smpl = addSample(sm, sf.sf2Idx, "Loopable", makeSine(44100, 220.0, 44100, 0.5f));

        ToolResult loopRes = reg.runTool("auto_loop", sm, IdList(smpl), ToolParamValues{});
        CHECK(loopRes.success);
        CHECK(loopRes.modified);
        CHECK(sm->get(smpl, champ_dwEndLoop).dwValue > sm->get(smpl, champ_dwStartLoop).dwValue);

        ToolParamValues xf;
        xf.setInt("duration_ms", 50);
        CHECK(reg.runTool("loop_crossfade", sm, IdList(smpl), xf).modified);

        ToolParamValues filt;
        filt.setDouble("high_pass_hz", 100.0);
        filt.setDouble("low_pass_hz", 4000.0);
        filt.setInt("order", 4);
        CHECK(reg.runTool("frequency_filter", sm, IdList(smpl), filt).modified);

        ToolParamValues tr;
        tr.setDouble("semitones", 12.0);
        uint32_t lenBefore = sm->get(smpl, champ_dwLength).dwValue;
        CHECK(reg.runTool("transpose_sample", sm, IdList(smpl), tr).modified);
        CHECK(sm->get(smpl, champ_dwLength).dwValue < lenBefore);
        CHECK(sm->get(smpl, champ_byOriginalPitch).bValue == 72);
    }

    SUBCASE("Link stereo, balance, mono conversion") {
        EltID sL = addSample(sm, sf.sf2Idx, "Piano_L", makeSine(10000, 440.0, 44100, 0.2f));
        EltID sR = addSample(sm, sf.sf2Idx, "Piano_R", makeSine(10000, 440.0, 44100, 0.8f));
        IdList pair;
        pair.push_back(sL);
        pair.push_back(sR);

        ToolResult linkRes = reg.runTool("link_stereo", sm, pair, ToolParamValues{});
        CHECK(linkRes.modified);
        CHECK(sm->get(sL, champ_sfSampleType).sfLinkValue == leftSample);
        CHECK(sm->get(sR, champ_sfSampleType).sfLinkValue == rightSample);
        CHECK(sm->get(sL, champ_wSampleLink).wValue == sR.indexElt);

        ToolResult balRes = reg.runTool("balance_adjustment", sm, IdList(sL), ToolParamValues{});
        CHECK(balRes.modified);
        auto dL = sm->getDataFloat(sL);
        auto dR = sm->getDataFloat(sR);
        CHECK(SampleUtils::rms(dL.data(), static_cast<uint32_t>(dL.size())) ==
              doctest::Approx(SampleUtils::rms(dR.data(), static_cast<uint32_t>(dR.size()))).epsilon(0.05));

        ToolParamValues monoParams = ToolParamValues::defaultsFrom(reg.findById("mono_conversion")->parameters());
        ToolResult monoRes = reg.runTool("mono_conversion", sm, IdList(sL), monoParams);
        CHECK(monoRes.modified);
        CHECK(sm->get(sL, champ_sfSampleType).sfLinkValue == monoSample);
        CHECK(sm->getSiblings(EltID(elementSmpl, sf.sf2Idx)).size() == 1);
    }
}

TEST_CASE("Instrument, preset, and maintenance batch tools") {
    SoundfontGuard sf("ToolsDivTest");
    ToolRegistry reg;
    SoundfontManager *sm = sf.sm;

    EltID s1 = addSample(sm, sf.sf2Idx, "C3", makeSine(2000, 130.81, 44100), 44100, 48);
    EltID s2 = addSample(sm, sf.sf2Idx, "C4", makeSine(2000, 261.63, 44100), 44100, 60);
    EltID sUnused = addSample(sm, sf.sf2Idx, "UnusedSmpl", makeSine(1000, 440.0, 44100), 44100, 69);
    (void)sUnused;

    EltID inst(elementInst, sf.sf2Idx);
    inst.indexElt = sm->add(inst);
    sm->set(inst, champ_name, std::string("Organ"));

    auto addDiv = [&](int smplIdx, uint8_t lo, uint8_t hi) {
        EltID div(elementInstSmpl, sf.sf2Idx, inst.indexElt);
        div.indexElt2 = sm->add(div);
        AttributeValue val{};
        val.wValue = static_cast<uint16_t>(smplIdx);
        sm->set(div, champ_sampleID, val);
        val.rValue = {lo, hi};
        sm->set(div, champ_keyRange, val);
        return div;
    };
    EltID d1 = addDiv(s1.indexElt, 47, 49);
    EltID d2 = addDiv(s2.indexElt, 59, 61);

    EltID unusedInst(elementInst, sf.sf2Idx);
    unusedInst.indexElt = sm->add(unusedInst);
    sm->set(unusedInst, champ_name, std::string("UnusedInst"));

    EltID prst(elementPrst, sf.sf2Idx);
    prst.indexElt = sm->add(prst);
    sm->set(prst, champ_name, std::string("ChurchOrgan"));
    AttributeValue val{};
    val.wValue = 0;
    sm->set(prst, champ_wBank, val);
    val.wValue = 19;
    sm->set(prst, champ_wPreset, val);

    EltID prstDiv(elementPrstInst, sf.sf2Idx, prst.indexElt);
    prstDiv.indexElt2 = sm->add(prstDiv);
    val.wValue = static_cast<uint16_t>(inst.indexElt);
    sm->set(prstDiv, champ_instrument, val);

    // Auto distribution expands adjacent zones across 0-127
    CHECK(reg.runTool("auto_distribution", sm, IdList(inst), ToolParamValues{}).modified);
    CHECK(sm->get(d1, champ_keyRange).rValue.byLo == 0);
    CHECK(sm->get(d2, champ_keyRange).rValue.byHi == 127);
    CHECK(sm->get(d1, champ_keyRange).rValue.byHi + 1 == sm->get(d2, champ_keyRange).rValue.byLo);

    // Celeste tuning
    ToolParamValues cel;
    cel.setDouble("base_hz", 2.0);
    cel.setDouble("coefficient", 2.0);
    CHECK(reg.runTool("celeste_tuning", sm, IdList(inst), cel).modified);
    CHECK(sm->get(d1, champ_fineTune).shValue > 0);

    // Change attenuation
    ToolParamValues att;
    att.setDouble("offset_db", 4.0);
    CHECK(reg.runTool("change_attenuation", sm, IdList(inst), att).modified);
    CHECK(sm->get(inst, champ_initialAttenuation).shValue == 100);

    // Preset list
    ToolResult listRes = reg.runTool("preset_list", sm, IdList(EltID(elementSf2, sf.sf2Idx)), ToolParamValues{});
    CHECK(listRes.success);
    CHECK(listRes.message.find("000:019 ChurchOrgan") != std::string::npos);

    // Duplicate by key (use small range first)
    val.rValue = {48, 50};
    sm->set(d1, champ_keyRange, val);
    val.rValue = {60, 61};
    sm->set(d2, champ_keyRange, val);
    CHECK(reg.runTool("duplicate_by_key", sm, IdList(inst), ToolParamValues{}).modified);
    CHECK(sm->getSiblings(EltID(elementInstSmpl, sf.sf2Idx, inst.indexElt)).size() == 5);

    // Clean unused removes UnusedInst and UnusedSmpl
    ToolResult cleanRes = reg.runTool("clean_unused", sm, IdList(EltID(elementSf2, sf.sf2Idx)), ToolParamValues{});
    CHECK(cleanRes.modified);
    CHECK(sm->getSiblings(EltID(elementInst, sf.sf2Idx)).size() == 1);
    CHECK(sm->getSiblings(EltID(elementSmpl, sf.sf2Idx)).size() == 2);
}

TEST_CASE("SampleUtils::deriveStereoBaseName and ToolAutoTune") {
    CHECK(SampleUtils::deriveStereoBaseName("snare_L", "snare_R") == "snare");
    CHECK(SampleUtils::deriveStereoBaseName("Piano (L)", "Piano (R)") == "Piano");
    CHECK(SampleUtils::deriveStereoBaseName("KickLeft", "KickRight") == "Kick");

    SoundfontGuard sf("AutoTuneTest");
    ToolRegistry reg;
    SoundfontManager *sm = sf.sm;
    REQUIRE(reg.findById("auto_tune") != nullptr);

    SUBCASE("Auto-tunes 440 Hz and 445 Hz mono samples") {
        EltID s440 = addSample(sm, sf.sf2Idx, "Sine440", makeSine(44100, 440.0, 44100, 0.5f), 44100, 60);
        AttributeValue corr{};
        corr.cValue = 17;
        sm->set(s440, champ_chPitchCorrection, corr);
        sm->endEditing("fixture");

        ToolResult res440 = reg.runTool("auto_tune", sm, IdList(s440), ToolParamValues{});
        CHECK(res440.success);
        CHECK(res440.modified);
        CHECK(sm->get(s440, champ_byOriginalPitch).bValue == 69);
        CHECK(sm->get(s440, champ_chPitchCorrection).cValue == 0);

        EltID s445 = addSample(sm, sf.sf2Idx, "Sine445", makeSine(44100, 445.0, 44100, 0.5f), 44100, 60);
        ToolResult res445 = reg.runTool("auto_tune", sm, IdList(s445), ToolParamValues{});
        CHECK(res445.success);
        CHECK(res445.modified);
        CHECK(sm->get(s445, champ_byOriginalPitch).bValue == 69);
        CHECK(std::abs(static_cast<int>(sm->get(s445, champ_chPitchCorrection).cValue) - (-20)) <= 2);
    }

    SUBCASE("Auto-tunes linked stereo pair identically in one undoable step") {
        EltID sL = addSample(sm, sf.sf2Idx, "Pad_L", makeSine(44100, 261.6256, 44100, 0.6f), 44100, 48);
        EltID sR = addSample(sm, sf.sf2Idx, "Pad_R", makeSine(44100, 261.6256, 44100, 0.2f), 44100, 48);
        AttributeValue val{};
        val.sfLinkValue = leftSample;
        sm->set(sL, champ_sfSampleType, val);
        val.wValue = static_cast<uint16_t>(sR.indexElt);
        sm->set(sL, champ_wSampleLink, val);
        val.sfLinkValue = rightSample;
        sm->set(sR, champ_sfSampleType, val);
        val.wValue = static_cast<uint16_t>(sL.indexElt);
        sm->set(sR, champ_wSampleLink, val);
        sm->endEditing("fixture");

        ToolResult res = reg.runTool("auto_tune", sm, IdList(sL), ToolParamValues{});
        CHECK(res.success);
        CHECK(res.modified);
        CHECK(sm->get(sL, champ_byOriginalPitch).bValue == 60);
        CHECK(sm->get(sR, champ_byOriginalPitch).bValue == 60);
        CHECK(sm->get(sL, champ_chPitchCorrection).cValue == sm->get(sR, champ_chPitchCorrection).cValue);

        sm->undo(sf.sf2Idx);
        CHECK(sm->get(sL, champ_byOriginalPitch).bValue == 48);
        CHECK(sm->get(sR, champ_byOriginalPitch).bValue == 48);
    }

    SUBCASE("Silent or unpitched sample leaves metadata unchanged") {
        std::vector<float> silent(4410, 0.0f);
        EltID sSilent = addSample(sm, sf.sf2Idx, "Silent", silent, 44100, 62);
        sm->endEditing("fixture");

        ToolResult res = reg.runTool("auto_tune", sm, IdList(sSilent), ToolParamValues{});
        CHECK_FALSE(res.modified);
        CHECK(sm->get(sSilent, champ_byOriginalPitch).bValue == 62);
    }
}
