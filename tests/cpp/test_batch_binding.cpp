#include "doctest.h"
#include "soundfontbinder.h"
#include "soundfontmanager.h"
#include <cmath>
#include <vector>

namespace {

std::vector<float> makeTone(uint32_t length, double freqHz, uint32_t sampleRate) {
    std::vector<float> buf(length);
    for (uint32_t i = 0; i < length; ++i) {
        buf[i] = 0.5f * static_cast<float>(std::sin(2.0 * 3.14159265358979 * freqHz * i / sampleRate));
    }
    return buf;
}

EltID addSample(SoundfontManager *sm, int sf2Idx, const std::string &name, uint8_t pitch) {
    EltID id(elementSmpl, sf2Idx);
    id.indexElt = sm->add(id);
    sm->set(id, champ_name, name);
    sm->setData(id, makeTone(4096, 440.0, 44100));
    AttributeValue val{};
    val.dwValue = 44100;
    sm->set(id, champ_dwSampleRate, val);
    val.bValue = pitch;
    sm->set(id, champ_byOriginalPitch, val);
    val.sfLinkValue = monoSample;
    sm->set(id, champ_sfSampleType, val);
    return id;
}

EltID addInstrument(SoundfontManager *sm, int sf2Idx, const std::string &name) {
    EltID id(elementInst, sf2Idx);
    id.indexElt = sm->add(id);
    sm->set(id, champ_name, name);
    return id;
}

EltID addPreset(SoundfontManager *sm, int sf2Idx, const std::string &name, uint16_t bank, uint16_t preset) {
    EltID id(elementPrst, sf2Idx);
    id.indexElt = sm->add(id);
    sm->set(id, champ_name, name);
    AttributeValue val{};
    val.wValue = bank;
    sm->set(id, champ_wBank, val);
    val.wValue = preset;
    sm->set(id, champ_wPreset, val);
    return id;
}

struct SfGuard {
    SoundfontManager *sm = SoundfontManager::getInstance();
    int sf2Idx = -1;
    explicit SfGuard(const std::string &name) {
        EltID id(elementSf2, -1);
        sf2Idx = sm->add(id);
        id.indexSf2 = sf2Idx;
        sm->set(id, champ_name, name);
        sm->clearNewEditing();
    }
    ~SfGuard() {
        if (sf2Idx >= 0) {
            int msg = 1;
            sm->remove(EltID(elementSf2, sf2Idx), &msg);
        }
    }
};

} // namespace

TEST_CASE("SoundfontBinder binds multiple samples to an instrument in one undoable step") {
    SfGuard sf("BatchBindSamplesTest");
    SoundfontManager *sm = sf.sm;

    EltID s1 = addSample(sm, sf.sf2Idx, "Piano_C3", 48);
    EltID s2 = addSample(sm, sf.sf2Idx, "Piano_C4", 60);
    EltID s3 = addSample(sm, sf.sf2Idx, "Piano_C5", 72);
    EltID inst = addInstrument(sm, sf.sf2Idx, "GrandPiano");
    sm->endEditing("fixture");

    IdList selection;
    selection.push_back(s1);
    selection.push_back(s2);
    selection.push_back(s3);
    selection.push_back(s2); // Duplicate in input should be deduplicated

    BatchBindResult res = SoundfontBinder::bindSamplesToInstrument(sm, sf.sf2Idx, selection, inst.indexElt);
    CHECK(res.success);
    CHECK(res.boundCount == 3);
    REQUIRE(res.createdZones.size() == 3);

    EltID divQuery(elementInstSmpl, sf.sf2Idx, inst.indexElt);
    std::vector<int> zones = sm->getSiblings(divQuery);
    REQUIRE(zones.size() == 3);

    // Single Undo reverses all 3 bindings at once
    REQUIRE(sm->isUndoable(sf.sf2Idx));
    sm->undo(sf.sf2Idx);
    CHECK(sm->getSiblings(divQuery).empty());

    // Redo restores all 3 bindings
    REQUIRE(sm->isRedoable(sf.sf2Idx));
    sm->redo(sf.sf2Idx);
    CHECK(sm->getSiblings(divQuery).size() == 3);
}

TEST_CASE("SoundfontBinder binds multiple instruments to a preset in one undoable step") {
    SfGuard sf("BatchBindInstsTest");
    SoundfontManager *sm = sf.sm;

    EltID inst1 = addInstrument(sm, sf.sf2Idx, "Strings");
    EltID inst2 = addInstrument(sm, sf.sf2Idx, "Pad");
    EltID prst = addPreset(sm, sf.sf2Idx, "LushStrings", 0, 0);
    sm->endEditing("fixture");

    IdList selection;
    selection.push_back(inst1);
    selection.push_back(inst2);

    BatchBindResult res = SoundfontBinder::bindInstrumentsToPreset(sm, sf.sf2Idx, selection, prst.indexElt);
    CHECK(res.success);
    CHECK(res.boundCount == 2);
    REQUIRE(res.createdZones.size() == 2);

    EltID layerQuery(elementPrstInst, sf.sf2Idx, prst.indexElt);
    CHECK(sm->getSiblings(layerQuery).size() == 2);

    sm->undo(sf.sf2Idx);
    CHECK(sm->getSiblings(layerQuery).empty());
}

TEST_CASE("SoundfontBinder rejects mixed-type or empty selections cleanly") {
    SfGuard sf("BatchBindInvalidTest");
    SoundfontManager *sm = sf.sm;

    EltID s1 = addSample(sm, sf.sf2Idx, "S1", 60);
    EltID inst = addInstrument(sm, sf.sf2Idx, "I1");
    sm->endEditing("fixture");

    IdList mixed;
    mixed.push_back(s1);
    mixed.push_back(inst);

    BatchBindResult r1 = SoundfontBinder::bindSamplesToInstrument(sm, sf.sf2Idx, mixed, inst.indexElt);
    CHECK_FALSE(r1.success);
    CHECK(r1.boundCount == 0);

    BatchBindResult r2 = SoundfontBinder::bindSamplesToInstrument(sm, sf.sf2Idx, IdList{}, inst.indexElt);
    CHECK_FALSE(r2.success);
    CHECK(r2.boundCount == 0);

    // Negative target / element indices must be rejected cleanly without OOB access
    BatchBindResult r3 = SoundfontBinder::bindSamplesToInstrument(sm, sf.sf2Idx, IdList(s1), -1);
    CHECK_FALSE(r3.success);
    CHECK(r3.boundCount == 0);

    BatchBindResult r4 = SoundfontBinder::bindSamplesToInstrument(sm, sf.sf2Idx, IdList(EltID(elementSmpl, sf.sf2Idx, -2)), inst.indexElt);
    CHECK_FALSE(r4.success);
    CHECK(r4.boundCount == 0);

    BatchBindResult r5 = SoundfontBinder::bindInstrumentsToPreset(sm, sf.sf2Idx, IdList(inst), -1);
    CHECK_FALSE(r5.success);
    CHECK(r5.boundCount == 0);
}

TEST_CASE("SoundfontBinder deletes multiple elements safely respecting references") {
    SfGuard sf("BatchDeleteTest");
    SoundfontManager *sm = sf.sm;

    EltID s1 = addSample(sm, sf.sf2Idx, "S1", 60);
    EltID s2 = addSample(sm, sf.sf2Idx, "S2", 62);
    EltID inst = addInstrument(sm, sf.sf2Idx, "I1");
    sm->endEditing("fixture");

    // Bind s1 to inst so s1 is referenced
    SoundfontBinder::bindSamplesToInstrument(sm, sf.sf2Idx, IdList(s1), inst.indexElt);

    // Negative index in deleteElements is ignored safely
    BatchDeleteResult invalidDel = SoundfontBinder::deleteElements(sm, IdList(EltID(elementInst, sf.sf2Idx, -1)));
    CHECK(invalidDel.deletedCount == 0);

    // Try deleting s1 and s2: s1 must be skipped, s2 deleted
    IdList delSmpls;
    delSmpls.push_back(s1);
    delSmpls.push_back(s2);
    BatchDeleteResult delRes = SoundfontBinder::deleteElements(sm, delSmpls);
    CHECK(delRes.deletedCount == 1);
    CHECK(delRes.skippedReferencedCount == 1);
    CHECK(sm->isValid(s1));
    CHECK_FALSE(sm->isValid(s2));

    // Delete inst AND s1 together: inst deletes first, freeing s1 to delete too
    IdList delBoth;
    delBoth.push_back(s1);
    delBoth.push_back(inst);
    BatchDeleteResult delBothRes = SoundfontBinder::deleteElements(sm, delBoth);
    CHECK(delBothRes.deletedCount == 2);
    CHECK(delBothRes.skippedReferencedCount == 0);
    CHECK_FALSE(sm->isValid(s1));
    CHECK_FALSE(sm->isValid(inst));

    // Single Undo restores both inst and s1
    REQUIRE(sm->isUndoable(sf.sf2Idx));
    sm->undo(sf.sf2Idx);
    CHECK(sm->isValid(s1));
    CHECK(sm->isValid(inst));
}

TEST_CASE("SoundfontBinder sets -50%/+50% pan when binding stereo L/R samples") {
    SfGuard sf("StereoBindPanTest");
    SoundfontManager *sm = sf.sm;

    EltID sL = addSample(sm, sf.sf2Idx, "Snare_L", 60);
    EltID sR = addSample(sm, sf.sf2Idx, "Snare_R", 60);
    AttributeValue val{};
    val.sfLinkValue = leftSample;
    sm->set(sL, champ_sfSampleType, val);
    val.wValue = static_cast<uint16_t>(sR.indexElt);
    sm->set(sL, champ_wSampleLink, val);
    val.sfLinkValue = rightSample;
    sm->set(sR, champ_sfSampleType, val);
    val.wValue = static_cast<uint16_t>(sL.indexElt);
    sm->set(sR, champ_wSampleLink, val);

    EltID inst = addInstrument(sm, sf.sf2Idx, "Kit");
    sm->endEditing("fixture");

    IdList pair;
    pair.push_back(sL);
    pair.push_back(sR);
    BatchBindResult res = SoundfontBinder::bindSamplesToInstrument(sm, sf.sf2Idx, pair, inst.indexElt);
    REQUIRE(res.success);
    REQUIRE(res.createdZones.size() == 2);
    CHECK(sm->get(res.createdZones[0], champ_pan).shValue == -500);
    CHECK(sm->get(res.createdZones[1], champ_pan).shValue == 500);
}
