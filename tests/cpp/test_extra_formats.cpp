#include "doctest.h"
#include "soundfontmanager.h"
#include "input/inputfactory.h"
#include "input/abstractinputparser.h"
#include "output/outputfactory.h"
#include "output/abstractoutput.h"
#include "utils.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

struct TempDirGuard {
    fs::path dir;
    explicit TempDirGuard(const std::string &name) {
        dir = fs::temp_directory_path() / name;
        std::error_code ec;
        fs::remove_all(dir, ec);
        fs::create_directories(dir, ec);
    }
    ~TempDirGuard() {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
};

int createFixtureSoundfont(SoundfontManager *sm) {
    EltID idSf2(elementSf2, -1);
    idSf2.indexSf2 = sm->add(idSf2);
    sm->set(idSf2, champ_name, std::string("TestFont"));

    // Create mono sine sample at 44100 Hz with valid loop
    EltID idSmpl(elementSmpl, idSf2.indexSf2);
    idSmpl.indexElt = sm->add(idSmpl);
    sm->set(idSmpl, champ_name, std::string("SineC4"));

    const uint32_t sampleRate = 44100;
    const uint32_t len = 4410;
    std::vector<float> audio(len);
    for (uint32_t i = 0; i < len; ++i) {
        audio[i] = 0.5f * std::sin(2.0f * 3.14159265f * 261.6256f * static_cast<float>(i) / static_cast<float>(sampleRate));
    }
    sm->setData(idSmpl, audio);

    AttributeValue val{};
    val.dwValue = sampleRate;
    sm->set(idSmpl, champ_dwSampleRate, val);
    val.dwValue = 441;
    sm->set(idSmpl, champ_dwStartLoop, val);
    val.dwValue = 2205;
    sm->set(idSmpl, champ_dwEndLoop, val);
    val.bValue = 60;
    sm->set(idSmpl, champ_byOriginalPitch, val);
    val.wValue = 0;
    sm->set(idSmpl, champ_wSampleLink, val);
    val.sfLinkValue = monoSample;
    sm->set(idSmpl, champ_sfSampleType, val);

    // Create instrument and bind sample
    EltID idInst(elementInst, idSf2.indexSf2);
    idInst.indexElt = sm->add(idInst);
    sm->set(idInst, champ_name, std::string("SineInst"));

    EltID idInstSmpl(elementInstSmpl, idSf2.indexSf2, idInst.indexElt);
    idInstSmpl.indexElt2 = sm->add(idInstSmpl);
    val.wValue = static_cast<uint16_t>(idSmpl.indexElt);
    sm->set(idInstSmpl, champ_sampleID, val);
    val.rValue = {0, 127};
    sm->set(idInstSmpl, champ_keyRange, val);
    val.wValue = 1;
    sm->set(idInstSmpl, champ_sampleModes, val);

    // Create preset and bind instrument
    EltID idPrst(elementPrst, idSf2.indexSf2);
    idPrst.indexElt = sm->add(idPrst);
    sm->set(idPrst, champ_name, std::string("SinePreset"));
    val.wValue = 0;
    sm->set(idPrst, champ_wBank, val);
    val.wValue = 0;
    sm->set(idPrst, champ_wPreset, val);

    EltID idPrstInst(elementPrstInst, idSf2.indexSf2, idPrst.indexElt);
    idPrstInst.indexElt2 = sm->add(idPrstInst);
    val.wValue = static_cast<uint16_t>(idInst.indexElt);
    sm->set(idPrstInst, champ_instrument, val);

    return idSf2.indexSf2;
}

} // namespace

TEST_CASE("Extra formats export and roundtrip (SFZ, DLS, CSV)") {
    TempDirGuard tmp("a11y_sf_extra_formats_test");
    SoundfontManager *sm = SoundfontManager::getInstance();
    int sf2Idx = createFixtureSoundfont(sm);

    SUBCASE("SFZ export and import") {
        std::string sfzTarget = Utils::pathToUtf8(tmp.dir / "export_sfz.sfz");
        std::unique_ptr<AbstractOutput> out(OutputFactory::getOutput(sfzTarget));
        REQUIRE(out != nullptr);
        out->process(sf2Idx, false);
        CHECK(out->isSuccess());

        fs::path outDir = tmp.dir / "export_sfz";
        CHECK(fs::is_directory(outDir));
        fs::path sfzFile;
        for (const auto &entry : fs::directory_iterator(outDir)) {
            if (entry.path().extension() == ".sfz") {
                sfzFile = entry.path();
                break;
            }
        }
        REQUIRE(!sfzFile.empty());

        std::unique_ptr<AbstractInputParser> in(InputFactory::getInput(Utils::pathToUtf8(sfzFile)));
        REQUIRE(in != nullptr);
        in->process(false);
        CHECK(in->isSuccess());
        int importedIdx = in->getSf2Index();
        CHECK(importedIdx >= 0);

        EltID smplParent(elementSmpl, importedIdx);
        CHECK(sm->getSiblings(smplParent).size() >= 1);
        EltID instParent(elementInst, importedIdx);
        CHECK(sm->getSiblings(instParent).size() >= 1);

        int msg = 0;
        sm->remove(EltID(elementSf2, importedIdx), &msg);
    }

    SUBCASE("DLS export and import") {
        std::string dlsPath = Utils::pathToUtf8(tmp.dir / "export.dls");
        std::unique_ptr<AbstractOutput> out(OutputFactory::getOutput(dlsPath));
        REQUIRE(out != nullptr);
        out->process(sf2Idx, false);
        CHECK(out->isSuccess());
        CHECK(fs::file_size(Utils::pathFromUtf8(dlsPath)) > 64);

        // Verify RIFF / DLS magic header
        std::ifstream ifs(Utils::pathFromUtf8(dlsPath), std::ios::binary);
        char header[12] {};
        ifs.read(header, 12);
        CHECK(std::string(header, 4) == "RIFF");
        CHECK(std::string(header + 8, 4) == "DLS ");

        std::unique_ptr<AbstractInputParser> in(InputFactory::getInput(dlsPath));
        REQUIRE(in != nullptr);
        in->process(false);
        CHECK(in->isSuccess());
        int importedIdx = in->getSf2Index();
        CHECK(importedIdx >= 0);

        EltID smplParent(elementSmpl, importedIdx);
        CHECK(sm->getSiblings(smplParent).size() >= 1);
        EltID prstParent(elementPrst, importedIdx);
        CHECK(sm->getSiblings(prstParent).size() >= 1);

        int msg = 0;
        sm->remove(EltID(elementSf2, importedIdx), &msg);
    }

    SUBCASE("CSV export creates sample, instrument, and preset tables") {
        std::string csvTarget = Utils::pathToUtf8(tmp.dir / "export_csv.csv");
        std::unique_ptr<AbstractOutput> out(OutputFactory::getOutput(csvTarget));
        REQUIRE(out != nullptr);
        out->process(sf2Idx, false);
        CHECK(out->isSuccess());

        fs::path outDir = tmp.dir / "export_csv";
        CHECK(fs::is_directory(outDir));
        CHECK(fs::exists(outDir / "samples.csv"));
        CHECK(fs::file_size(outDir / "samples.csv") > 20);

        bool foundInst = false;
        bool foundPrst = false;
        for (const auto &entry : fs::directory_iterator(outDir)) {
            std::string fname = Utils::pathToUtf8(entry.path().filename());
            if (fname.rfind("instrument ", 0) == 0) foundInst = true;
            if (fname.rfind("preset ", 0) == 0) foundPrst = true;
        }
        CHECK(foundInst);
        CHECK(foundPrst);
    }

    int msg = 0;
    sm->remove(EltID(elementSf2, sf2Idx), &msg);
}
