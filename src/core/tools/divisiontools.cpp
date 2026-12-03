/***************************************************************************
**  a11y_soundfont - Pure C++17 instrument & preset batch tools           **
**  Adapted from Polyphone (GPL-3.0)                                      **
***************************************************************************/

#include "divisiontools.h"
#include "soundfontmanager.h"
#include "model/soundfonts.h"
#include "model/soundfont.h"
#include "model/instprst.h"
#include "model/division.h"
#include "attribute.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <utility>
#include <vector>

namespace Tools
{

namespace {

int getMaxKeySplit(int key, int nextKey)
{
    return std::min(key + (127 - key) / 20, static_cast<int>(std::floor(static_cast<double>(2 * key + nextKey) / 3.0)));
}

void copyDivisionGensAndMods(SoundfontManager *sm, bool isInst, EltID idFrom, EltID idTo)
{
    idFrom.typeElement = isInst ? elementInstSmplGen : elementPrstInstGen;
    for (int champ : sm->getSiblings(idFrom))
        sm->set(idTo, static_cast<AttributeType>(champ), sm->get(idFrom.parent(), static_cast<AttributeType>(champ)));

    idFrom.typeElement = idTo.typeElement = isInst ? elementInstSmplMod : elementPrstInstMod;
    for (int modIdx : sm->getSiblings(idFrom))
    {
        idFrom.indexMod = modIdx;
        idTo.indexMod = sm->add(idTo);
        sm->set(idTo, champ_modAmount, sm->get(idFrom, champ_modAmount));
        sm->set(idTo, champ_sfModSrcOper, sm->get(idFrom, champ_sfModSrcOper));
        sm->set(idTo, champ_sfModAmtSrcOper, sm->get(idFrom, champ_sfModAmtSrcOper));
        sm->set(idTo, champ_sfModDestOper, sm->get(idFrom, champ_sfModDestOper));
        sm->set(idTo, champ_sfModTransOper, sm->get(idFrom, champ_sfModTransOper));
    }
}

} // namespace

// ---- ToolAutoDistribution ----

ToolResult ToolAutoDistribution::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &)
{
    if (!isCompatible(ids))
        return {false, false, "Select one or more instruments first."};

    IdList copy = ids;
    const IdList targetInsts = copy.getSelectedIds(elementInst);

    int instCount = 0;
    for (const EltID &instId : targetInsts)
    {
        EltID divParent(elementInstSmpl, instId.indexSf2, instId.indexElt);
        std::vector<std::pair<int, EltID>> sortedDivs;
        for (int divIdx : sm->getSiblings(divParent))
        {
            EltID divId(elementInstSmpl, instId.indexSf2, instId.indexElt, divIdx);
            int note = 0;
            if (sm->isSet(divId, champ_overridingRootKey))
                note = sm->get(divId, champ_overridingRootKey).wValue;
            else
            {
                EltID smplId(elementSmpl, divId.indexSf2, sm->get(divId, champ_sampleID).wValue);
                note = sm->get(smplId, champ_byOriginalPitch).bValue;
            }
            sortedDivs.emplace_back(note, divId);
        }

        if (sortedDivs.empty())
            continue;

        std::stable_sort(sortedDivs.begin(), sortedDivs.end(), [](const auto &a, const auto &b) {
            return a.first < b.first;
        });

        AttributeValue val{};
        int prevNote = -1;
        for (size_t i = 0; i < sortedDivs.size(); ++i)
        {
            int note = sortedDivs[i].first;
            if (note != prevNote)
            {
                int nextNote = -1;
                for (size_t j = i + 1; j < sortedDivs.size(); ++j)
                {
                    if (sortedDivs[j].first != note)
                    {
                        nextNote = sortedDivs[j].first;
                        break;
                    }
                }

                val.rValue.byLo = (prevNote == -1) ? 0 : static_cast<uint8_t>(std::min(127, static_cast<int>(val.rValue.byHi) + 1));
                if (nextNote == -1)
                    val.rValue.byHi = 127;
                else
                {
                    int maxKey = getMaxKeySplit(note, nextNote);
                    val.rValue.byHi = static_cast<uint8_t>(std::max(static_cast<int>(val.rValue.byLo), maxKey));
                }
                prevNote = note;
            }

            RangesType cur = sm->get(sortedDivs[i].second, champ_keyRange).rValue;
            if (cur.byLo != val.rValue.byLo || cur.byHi != val.rValue.byHi)
                sm->set(sortedDivs[i].second, champ_keyRange, val);
        }
        ++instCount;
    }

    return {true, instCount > 0, "Distributed key ranges on " + std::to_string(instCount) + " instrument(s)."};
}

// ---- ToolCelesteTuning ----

std::vector<ToolParamDef> ToolCelesteTuning::parameters() const
{
    return {
        {"base_hz", "Beat frequency at C4 (Hz)", "Beats per second at middle C (can be negative).", ToolParamType::Double, 1.5, -30.0, 30.0, 0.1, 2, false, {}},
        {"coefficient", "Octave scaling factor", "Multiplier per octave below C4 (e.g. 2.0 halves beats each octave up).", ToolParamType::Double, 2.0, 0.1, 10.0, 0.1, 2, false, {}}
    };
}

ToolResult ToolCelesteTuning::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params)
{
    if (!isCompatible(ids))
        return {false, false, "Select one or more instruments first."};

    double baseHz = params.getDouble("base_hz", 1.5);
    double coef = std::max(0.01, params.getDouble("coefficient", 2.0));
    int count = 0;

    IdList copy = ids;
    const IdList targetInsts = copy.getSelectedIds(elementInst);

    for (const EltID &idInst : targetInsts)
    {
        auto effective = [&](EltID idDiv, AttributeType champ) -> AttributeValue {
            if (sm->isSet(idDiv, champ))
                return sm->get(idDiv, champ);
            if (sm->isSet(idInst, champ))
                return sm->get(idInst, champ);
            return AttributeBase::getDefaultStoredValue(champ, false);
        };

        EltID idDiv(elementInstSmpl, idInst.indexSf2, idInst.indexElt);
        for (int divIdx : sm->getSiblings(idDiv))
        {
            idDiv.indexElt2 = divIdx;

            double keyMid = 0.0;
            int keynum = effective(idDiv, champ_keynum).shValue;
            if (keynum >= 0)
                keyMid = keynum;
            else
            {
                RangesType kr = effective(idDiv, champ_keyRange).rValue;
                keyMid = 0.5 * (kr.byLo + kr.byHi);
            }

            EltID idSmpl(elementSmpl, idDiv.indexSf2, sm->get(idDiv, champ_sampleID).wValue);
            int samplePitch = sm->get(idSmpl, champ_byOriginalPitch).bValue;
            int rootKey = effective(idDiv, champ_overridingRootKey).shValue;
            if (rootKey < 0)
                rootKey = samplePitch;
            double noteMid = samplePitch + 0.01 * effective(idDiv, champ_scaleTuning).shValue * (keyMid - rootKey) +
                             effective(idDiv, champ_coarseTune).shValue;
            double frequency = 440.0 * std::pow(2.0, (noteMid - 69.0) / 12.0);

            double bps = std::clamp(baseHz * std::pow(coef, (60.0 - keyMid) / 12.0), -30.0, 30.0);
            int fineTune = 0;
            if (bps > 0.0)
                fineTune = std::clamp(static_cast<int>(std::llround(1200.0 * std::log(1.0 + bps / frequency) / std::log(2.0))), 1, 99);
            else if (bps < 0.0)
                fineTune = (frequency + bps > 0.0) ? std::clamp(static_cast<int>(std::llround(1200.0 * std::log(1.0 + bps / frequency) / std::log(2.0))), -99, -1) : -99;

            if (sm->get(idDiv, champ_fineTune).shValue != fineTune)
            {
                AttributeValue val{};
                val.shValue = static_cast<int16_t>(fineTune);
                sm->set(idDiv, champ_fineTune, val);
                ++count;
            }
        }
    }

    return {true, count > 0, "Applied celeste tuning to " + std::to_string(count) + " division(s)."};
}

// ---- ToolChangeAttenuation ----

std::vector<ToolParamDef> ToolChangeAttenuation::parameters() const
{
    return {
        {"offset_db", "Attenuation offset (dB)", "Positive increases attenuation (quieter); negative decreases attenuation.", ToolParamType::Double, 0.0, -57.6, 57.6, 0.4, 2, false, {}}
    };
}

ToolResult ToolChangeAttenuation::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params)
{
    if (!isCompatible(ids) || ids.empty())
        return {false, false, "Select one or more instruments or presets first."};

    bool isInst = (ids[0].typeElement == elementInst || ids[0].typeElement == elementInstSmpl);
    int offset = static_cast<int>(std::llround(25.0 * params.getDouble("offset_db", 0.0)));
    if (offset == 0)
        return {true, false, "Attenuation offset is 0 dB; no changes applied."};

    int clampedCount = 0;
    auto clampOffset = [&](int v) {
        int lo = isInst ? 0 : -1440;
        int c = std::clamp(v, lo, 1440);
        if (c != v)
            ++clampedCount;
        return static_cast<int16_t>(c);
    };

    IdList copy = ids;
    const IdList targets = copy.getSelectedIds(isInst ? elementInst : elementPrst);

    int modified = 0;
    for (const EltID &id : targets)
    {
        AttributeValue val{};
        int baseAtt = sm->isSet(id, champ_initialAttenuation) ? sm->get(id, champ_initialAttenuation).shValue : 0;
        val.shValue = clampOffset(baseAtt + offset);
        sm->set(id, champ_initialAttenuation, val);

        EltID idLinked(isInst ? elementInstSmpl : elementPrstInst, id.indexSf2, id.indexElt);
        for (int divIdx : sm->getSiblings(idLinked))
        {
            idLinked.indexElt2 = divIdx;
            if (sm->isSet(idLinked, champ_initialAttenuation))
            {
                val.shValue = clampOffset(sm->get(idLinked, champ_initialAttenuation).shValue + offset);
                sm->set(idLinked, champ_initialAttenuation, val);
            }
        }
        ++modified;
    }

    std::string msg = "Adjusted attenuation on " + std::to_string(modified) + (isInst ? " instrument(s)." : " preset(s).");
    if (clampedCount > 0)
        msg += " Note: " + std::to_string(clampedCount) + " value(s) reached SF2 attenuation bounds.";
    return {true, modified > 0, msg};
}

// ---- ToolTransposeInstrument ----

std::vector<ToolParamDef> ToolTransposeInstrument::parameters() const
{
    return {
        {"semitones", "Shift (semitones)", "Pitch shift in semitones.", ToolParamType::Double, 0.0, -48.0, 48.0, 1.0, 2, false, {}},
        {"adapt_key_ranges", "Adapt key ranges", "Also shift key ranges to match transposed notes.", ToolParamType::Bool, 0, 0, 1, 1, 0, true, {}}
    };
}

ToolResult ToolTransposeInstrument::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params)
{
    if (!isCompatible(ids))
        return {false, false, "Select one or more instruments first."};

    double shift = params.getDouble("semitones", 0.0);
    bool adaptRanges = params.getBool("adapt_key_ranges", true);
    int semiTones = static_cast<int>(std::llround(shift));
    int correction = static_cast<int>(std::llround(100.0 * (shift - semiTones)));

    IdList copy = ids;
    const IdList targetInsts = copy.getSelectedIds(elementInst);

    int count = 0;
    int clamped = 0;
    for (const EltID &id : targetInsts)
    {
        EltID divId(elementInstSmpl, id.indexSf2, id.indexElt);
        auto sibs = sm->getSiblings(divId);
        if (sibs.empty())
            continue;

        for (int divIdx : sibs)
        {
            divId.indexElt2 = divIdx;
            AttributeValue valeur{};

            if (adaptRanges)
            {
                int lo = sm->get(divId, champ_keyRange).rValue.byLo - semiTones;
                int hi = sm->get(divId, champ_keyRange).rValue.byHi - semiTones;
                if (lo < 0 || lo > 127 || hi < 0 || hi > 127)
                    ++clamped;
                valeur.rValue.byLo = static_cast<uint8_t>(std::clamp(lo, 0, 127));
                valeur.rValue.byHi = static_cast<uint8_t>(std::clamp(hi, 0, 127));
                sm->set(divId, champ_keyRange, valeur);
            }

            EltID idSmpl(elementSmpl, divId.indexSf2, sm->get(divId, champ_sampleID).wValue);
            int rootKey = sm->get(idSmpl, champ_byOriginalPitch).bValue;
            if (sm->isSet(id, champ_overridingRootKey))
                rootKey = sm->get(id, champ_overridingRootKey).wValue;
            if (sm->isSet(divId, champ_overridingRootKey))
                rootKey = sm->get(divId, champ_overridingRootKey).wValue;

            rootKey -= semiTones;
            if (rootKey < 0 || rootKey > 127)
                ++clamped;
            valeur.wValue = static_cast<uint16_t>(std::clamp(rootKey, 0, 127));
            sm->set(divId, champ_overridingRootKey, valeur);

            int fineTune = sm->isSet(divId, champ_fineTune) ? sm->get(divId, champ_fineTune).shValue
                                                            : (sm->isSet(id, champ_fineTune) ? sm->get(id, champ_fineTune).shValue : 0);
            int coarseTune = sm->isSet(divId, champ_coarseTune) ? sm->get(divId, champ_coarseTune).shValue
                                                                : (sm->isSet(id, champ_coarseTune) ? sm->get(id, champ_coarseTune).shValue : 0);

            fineTune += correction;
            while (fineTune >= 100) { fineTune -= 100; coarseTune += 1; }
            while (fineTune <= -100) { fineTune += 100; coarseTune -= 1; }

            valeur.shValue = static_cast<int16_t>(fineTune);
            sm->set(divId, champ_fineTune, valeur);
            valeur.shValue = static_cast<int16_t>(coarseTune);
            sm->set(divId, champ_coarseTune, valeur);
        }

        sm->simplify(divId, champ_fineTune);
        sm->simplify(divId, champ_coarseTune);
        ++count;
    }

    std::string msg = "Transposed " + std::to_string(count) + " instrument(s).";
    if (clamped > 0)
        msg += " Warning: " + std::to_string(clamped) + " key/root values were clamped to 0-127.";
    return {true, count > 0, msg};
}

// ---- ToolDuplicateByKey ----

ToolResult ToolDuplicateByKey::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &)
{
    if (!isCompatible(ids) || ids.empty())
        return {false, false, "Select one or more instruments or presets first."};

    bool isInst = (ids[0].typeElement == elementInst || ids[0].typeElement == elementInstSmpl);
    IdList copy = ids;
    const IdList targets = copy.getSelectedIds(isInst ? elementInst : elementPrst);
    int createdCount = 0;

    for (const EltID &parentId : targets)
    {
        Soundfont *sf = sm->getSoundfonts()->getSoundfont(parentId.indexSf2);
        InstPrst *elt = isInst ? sf->getInstrument(parentId.indexElt) : sf->getPreset(parentId.indexElt);
        if (!elt)
            continue;

        bool globalSet = elt->getGlobalDivision()->isSet(champ_keyRange);
        RangesType globalRange = globalSet ? elt->getGlobalDivision()->getGen(champ_keyRange).rValue : RangesType{0, 127};

        std::vector<std::pair<EltID, RangesType>> toSplit;
        for (Division *div : elt->getDivisions().values())
        {
            if (div->isHidden())
                continue;
            RangesType kr{0, 127};
            if (div->isSet(champ_keyRange))
                kr = div->getGen(champ_keyRange).rValue;
            else if (globalSet)
                kr = globalRange;

            if (kr.byHi < kr.byLo)
                std::swap(kr.byHi, kr.byLo);
            if (kr.byLo != kr.byHi)
                toSplit.emplace_back(div->getId(), kr);
        }

        for (const auto &item : toSplit)
        {
            EltID origId = item.first;
            int lo = item.second.byLo;
            int hi = item.second.byHi;

            AttributeValue val{};
            val.rValue = {static_cast<uint8_t>(lo), static_cast<uint8_t>(lo)};
            sm->set(origId, champ_keyRange, val);

            for (int key = lo + 1; key <= hi; ++key)
            {
                EltID newId = origId;
                newId.indexElt2 = sm->add(origId);
                copyDivisionGensAndMods(sm, isInst, origId, newId);
                val.rValue = {static_cast<uint8_t>(key), static_cast<uint8_t>(key)};
                sm->set(newId, champ_keyRange, val);
                ++createdCount;
            }
        }
    }

    return {true, createdCount > 0, "Created " + std::to_string(createdCount) + " single-key division(s)."};
}

void registerDivisionTools(std::vector<std::unique_ptr<ITool>> &out)
{
    out.push_back(std::make_unique<ToolAutoDistribution>());
    out.push_back(std::make_unique<ToolCelesteTuning>());
    out.push_back(std::make_unique<ToolChangeAttenuation>());
    out.push_back(std::make_unique<ToolTransposeInstrument>());
    out.push_back(std::make_unique<ToolDuplicateByKey>());
}

} // namespace Tools
