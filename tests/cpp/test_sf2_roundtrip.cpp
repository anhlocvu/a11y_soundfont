#include "doctest.h"

#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "basetypes.h"
#include "duplicator.h"
#include "input/abstractinputparser.h"
#include "input/inputfactory.h"
#include "output/abstractoutput.h"
#include "output/outputfactory.h"
#include "soundfontmanager.h"
#include "utils.h"

namespace
{
std::vector<float> makeTone(double freqHz, uint32_t sampleRate, uint32_t length)
{
    std::vector<float> buf(length, 0.0f);
    constexpr double kTwoPi = 6.28318530717958647692;
    for (uint32_t i = 0; i < length; ++i)
        buf[i] = 0.5f * static_cast<float>(std::sin(kTwoPi * freqHz * i / sampleRate));
    return buf;
}
} // namespace

TEST_CASE("SoundfontManager creates, edits, undoes/redoes, and round-trips SF2 via InputFactory and OutputFactory")
{
    Utils::prepareStaticVariables();
    SoundfontManager *sm = SoundfontManager::getInstance();
    REQUIRE(sm != nullptr);

    // 1. Create empty SF2
    std::unique_ptr<AbstractInputParser> newParser(InputFactory::getInput(""));
    REQUIRE(newParser != nullptr);
    newParser->process(false);
    REQUIRE(newParser->isSuccess());
    const int sf2Index = newParser->getSf2Index();
    REQUIRE(sf2Index >= 0);

    const EltID idSf2(elementSf2, sf2Index);
    CHECK(sm->set(idSf2, champ_name, std::string("A11y Test Bank")) == 0);

    // 2. Add sample with loop & pitch metadata
    EltID idSmpl(elementSmpl, sf2Index);
    idSmpl.indexElt = sm->add(idSmpl);
    REQUIRE(idSmpl.indexElt >= 0);

    sm->set(idSmpl, champ_name, std::string("SineA4"));
    const std::vector<float> sine = makeTone(441.0, 44100, 4410);
    CHECK(sm->setData(idSmpl, sine) == 0);

    AttributeValue val{};
    val.dwValue = 44100;
    sm->set(idSmpl, champ_dwSampleRate, val);
    val.dwValue = static_cast<uint32_t>(sine.size());
    sm->set(idSmpl, champ_dwLength, val);
    val.dwValue = 100;
    sm->set(idSmpl, champ_dwStartLoop, val);
    val.dwValue = 4100;
    sm->set(idSmpl, champ_dwEndLoop, val);
    val.wValue = 16;
    sm->set(idSmpl, champ_bpsFile, val);
    val.wValue = 1;
    sm->set(idSmpl, champ_wChannels, val);
    val.bValue = 69;
    sm->set(idSmpl, champ_byOriginalPitch, val);
    val.sfLinkValue = monoSample;
    sm->set(idSmpl, champ_sfSampleType, val);

    // 3. Create instrument + division pointing to sample
    EltID idInst(elementInst, sf2Index);
    idInst.indexElt = sm->add(idInst);
    sm->set(idInst, champ_name, std::string("LeadSine"));

    EltID idInstSmpl(elementInstSmpl, sf2Index, idInst.indexElt);
    idInstSmpl.indexElt2 = sm->add(idInstSmpl);
    val.wValue = static_cast<uint16_t>(idSmpl.indexElt);
    sm->set(idInstSmpl, champ_sampleID, val);
    val.rValue = {36, 84};
    sm->set(idInstSmpl, champ_keyRange, val);
    sm->endEditing("test:setup");

    // 4. Undo / Redo rename check
    CHECK(sm->set(idInst, champ_name, std::string("RenamedInst")) == 0);
    sm->endEditing("test:rename");
    CHECK(sm->getQstr(idInst, champ_name) == "RenamedInst");
    REQUIRE(sm->isUndoable(sf2Index));
    sm->undo(sf2Index);
    CHECK(sm->getQstr(idInst, champ_name) == "LeadSine");
    REQUIRE(sm->isRedoable(sf2Index));
    sm->redo(sf2Index);
    CHECK(sm->getQstr(idInst, champ_name) == "RenamedInst");

    // 5. Create preset (Bank 0, Preset 5) referencing instrument
    EltID idPrst(elementPrst, sf2Index);
    idPrst.indexElt = sm->add(idPrst);
    sm->set(idPrst, champ_name, std::string("LeadPreset"));
    val.wValue = 0;
    sm->set(idPrst, champ_wBank, val);
    val.wValue = 5;
    sm->set(idPrst, champ_wPreset, val);

    EltID idPrstInst(elementPrstInst, sf2Index, idPrst.indexElt);
    idPrstInst.indexElt2 = sm->add(idPrstInst);
    val.wValue = static_cast<uint16_t>(idInst.indexElt);
    sm->set(idPrstInst, champ_instrument, val);
    sm->endEditing("test:preset");

    // 6. Save to temporary SF2 file
    const std::filesystem::path tmpSf2 = std::filesystem::temp_directory_path() / "a11y_sf_test_roundtrip.sf2";
    std::filesystem::remove(tmpSf2);

    std::unique_ptr<AbstractOutput> writer(OutputFactory::getOutput(Utils::pathToUtf8(tmpSf2)));
    REQUIRE(writer != nullptr);
    writer->process(sf2Index, false);
    REQUIRE(writer->isSuccess());
    REQUIRE(std::filesystem::exists(tmpSf2));

    // 7. Close original SF2 and reload saved SF2
    sm->remove(idSf2);

    std::unique_ptr<AbstractInputParser> reader(InputFactory::getInput(Utils::pathToUtf8(tmpSf2)));
    REQUIRE(reader != nullptr);
    reader->process(false);
    REQUIRE(reader->isSuccess());
    const int reloadedSf2 = reader->getSf2Index();
    REQUIRE(reloadedSf2 >= 0);

    CHECK(sm->getQstr(EltID(elementSf2, reloadedSf2), champ_name) == "A11y Test Bank");

    EltID reloadedSmplRoot(elementSmpl, reloadedSf2);
    const std::vector<int> smpls = sm->getSiblings(reloadedSmplRoot);
    REQUIRE(smpls.size() == 1);
    const EltID reloadedSmpl(elementSmpl, reloadedSf2, smpls[0]);
    CHECK(sm->getQstr(reloadedSmpl, champ_name) == "SineA4");
    CHECK(sm->get(reloadedSmpl, champ_dwSampleRate).dwValue == 44100);
    CHECK(sm->get(reloadedSmpl, champ_dwStartLoop).dwValue == 100);
    CHECK(sm->get(reloadedSmpl, champ_dwEndLoop).dwValue == 4100);
    CHECK(sm->get(reloadedSmpl, champ_byOriginalPitch).bValue == 69);

    EltID reloadedInstRoot(elementInst, reloadedSf2);
    const std::vector<int> insts = sm->getSiblings(reloadedInstRoot);
    REQUIRE(insts.size() == 1);
    const EltID reloadedInst(elementInst, reloadedSf2, insts[0]);
    CHECK(sm->getQstr(reloadedInst, champ_name) == "RenamedInst");

    EltID reloadedPrstRoot(elementPrst, reloadedSf2);
    const std::vector<int> prsts = sm->getSiblings(reloadedPrstRoot);
    REQUIRE(prsts.size() == 1);
    const EltID reloadedPrst(elementPrst, reloadedSf2, prsts[0]);
    CHECK(sm->getQstr(reloadedPrst, champ_name) == "LeadPreset");
    CHECK(sm->get(reloadedPrst, champ_wBank).wValue == 0);
    CHECK(sm->get(reloadedPrst, champ_wPreset).wValue == 5);

    sm->remove(EltID(elementSf2, reloadedSf2));
    SoundfontManager::kill();
    InputFactory::clear();
    std::filesystem::remove(tmpSf2);
}
