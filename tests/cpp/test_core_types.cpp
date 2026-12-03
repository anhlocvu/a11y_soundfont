#include "doctest.h"

#include <sstream>
#include "basetypes.h"
#include "indexedelementlist.h"
#include "utils.h"

TEST_CASE("EltID parent and comparison semantics")
{
    EltID instSmpl(elementInstSmpl, 1, 4, 7, -1);
    CHECK(instSmpl.parent() == EltID(elementInst, 1, 4));
    CHECK(instSmpl.parent().parent(true) == EltID(elementRootInst, 1));
    CHECK(instSmpl.parent().parent(false) == EltID(elementSf2, 1));
    CHECK_FALSE(instSmpl.isPrst());

    EltID prstInst(elementPrstInst, 2, 3, 5, -1);
    CHECK(prstInst.isPrst());
    CHECK(prstInst != instSmpl);
}

TEST_CASE("IdList selection projection and type checks")
{
    IdList list;
    list.push_back(EltID(elementInstSmpl, 0, 2, 0));
    list.push_back(EltID(elementInstSmpl, 0, 2, 1));
    list.push_back(EltID(elementInstSmpl, 0, 5, 3));

    CHECK(list.areAllWithType(elementInst));
    CHECK_FALSE(list.areAllWithType(elementSmpl));
    CHECK(list.sameType());

    IdList insts = list.getSelectedIds(elementInst);
    REQUIRE(insts.size() == 2);
    CHECK(insts[0] == EltID(elementInst, 0, 2));
    CHECK(insts[1] == EltID(elementInst, 0, 5));

    IdList zones = list.getSelectedIds(elementInstSmpl);
    REQUIRE(zones.size() == 3);
    CHECK(zones[1].indexElt2 == 1);
}

TEST_CASE("IndexedElementList preserves indices across deletions")
{
    IndexedElementList<int *> list;
    int a = 10, b = 20, c = 30;
    CHECK(list.add(&a) == 0);
    CHECK(list.add(&b) == 1);
    CHECK(list.add(&c) == 2);
    CHECK(list.positionCount() == 3);

    CHECK(list.takeAtIndex(1) == &b);
    CHECK(list.atIndex(1) == nullptr);
    CHECK(list.positionCount() == 2);
    CHECK(list.positionOfIndex(2) == 1);
    CHECK(*list.atPosition(1) == 30);
}

TEST_CASE("Serializable little-endian types round-trip via iostreams")
{
    std::stringstream ss;
    quint32Reversed u32(0x12345678u);
    quint16Reversed u16(0xABCDu);
    qint16Reversed s16(-1234);
    SFModulator mod{};
    mod.Type = ModType::typeLinear;
    mod.isBipolar = true;
    mod.isDescending = false;
    mod.CC = true;
    mod.Index = 7;

    ss << u32 << u16 << s16 << mod;

    quint32Reversed r32;
    quint16Reversed r16;
    qint16Reversed rs16;
    SFModulator rmod{};
    ss >> r32 >> r16 >> rs16 >> rmod;

    CHECK(r32.value == 0x12345678u);
    CHECK(r16.value == 0xABCDu);
    CHECK(rs16.value == -1234);
    CHECK(rmod.Type == ModType::typeLinear);
    CHECK(rmod.isBipolar == true);
    CHECK(rmod.isDescending == false);
    CHECK(rmod.CC == true);
    CHECK(rmod.Index == 7);
}

TEST_CASE("Attribute English descriptions and modulator lists")
{
    CHECK(Attribute::getDescription(champ_keyRange, false) == "Key range");
    CHECK(Attribute::getDescription(champ_initialFilterFc, false) == "Filter cutoff (Hz)");
    CHECK(Attribute::getDescription(champ_initialFilterFc, true) == "Filter cutoff (multiplier)");
    CHECK(Attribute::isValidAttributeForMod(champ_overridingRootKey, false));
    CHECK_FALSE(Attribute::isValidAttributeForMod(champ_overridingRootKey, true));
}

TEST_CASE("Utils natural ordering, text normalization, and formatting")
{
    Utils::prepareStaticVariables();
    CHECK(Utils::naturalOrder("Piano 2", "Piano 10") < 0);
    CHECK(Utils::naturalOrder("01", "1") < 0);
    CHECK(Utils::naturalOrder("Piano", "piano") < 0);
    CHECK(Utils::naturalOrder("Same", "Same") == 0);

    CHECK(Utils::removeAccents("píànô") == "piano");
    CHECK(Utils::simplifySpaces("  Hello   world \t!  ") == "Hello world !");
    CHECK(Utils::commonPart({"Flute-01", "Flute-02", "Flute-03"}) == "Flute");
    CHECK(Utils::commonPart({"Violin 060L", "Violin 060R"}) == "Violin");

    const int32_t i24 = Utils::floatToInt24(0.5f);
    CHECK(Utils::int24ToFloat(i24) == doctest::Approx(0.5f).epsilon(0.001));
    CHECK(Utils::getFormattedSize(512) == "512 bytes");
}
