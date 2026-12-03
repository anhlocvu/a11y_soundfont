/***************************************************************************
**  a11y_soundfont - Pure C++17 sample batch tools                        **
**  Adapted from Polyphone (GPL-3.0)                                      **
***************************************************************************/

#include "sampletools.h"
#include "soundfontmanager.h"
#include "sampleutils.h"
#include "sampletrimming.h"
#include "soundanalyzer.h"
#include "attribute.h"
#include "utils.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace Tools
{

namespace {

constexpr double kInvSqrt2 = 0.70710678118654752440;

bool getLinkedSample(SoundfontManager *sm, EltID idSmpl, EltID &idLinked)
{
    SFSampleLink type = sm->get(idSmpl, champ_sfSampleType).sfLinkValue;
    if (type == linkInvalid || type == monoSample || type == RomMonoSample)
        return false;

    idLinked = idSmpl;
    idLinked.indexElt = sm->get(idSmpl, champ_wSampleLink).wValue;
    return idLinked.indexElt != idSmpl.indexElt && sm->isValid(idLinked);
}

AttributeValue getInstDivOrGlobalValue(SoundfontManager *sm, EltID idDiv, AttributeType champ)
{
    if (sm->isSet(idDiv, champ))
        return sm->get(idDiv, champ);

    EltID idInst(elementInst, idDiv.indexSf2, idDiv.indexElt);
    if (sm->isSet(idInst, champ))
        return sm->get(idInst, champ);

    return Attribute::getDefaultStoredValue(champ, false);
}

void mergeSplitAttr(SoundfontManager *sm, EltID idLeft, EltID idRight,
                    AttributeType champFine, AttributeType champCoarse, int coarseFactor)
{
    if (!sm->isSet(idLeft, champFine) && !sm->isSet(idLeft, champCoarse) &&
        !sm->isSet(idRight, champFine) && !sm->isSet(idRight, champCoarse))
        return;

    double left = getInstDivOrGlobalValue(sm, idLeft, champFine).shValue +
                  coarseFactor * getInstDivOrGlobalValue(sm, idLeft, champCoarse).shValue;
    double right = getInstDivOrGlobalValue(sm, idRight, champFine).shValue +
                   coarseFactor * getInstDivOrGlobalValue(sm, idRight, champCoarse).shValue;
    int total = static_cast<int>(std::llround(0.5 * (left + right)));

    AttributeType champs[2] = {champFine, champCoarse};
    int values[2] = {total % coarseFactor, total / coarseFactor};
    for (int i = 0; i < 2; ++i)
    {
        if (sm->isSet(idLeft, champs[i]) || sm->isSet(idRight, champs[i]) ||
            values[i] != getInstDivOrGlobalValue(sm, idLeft, champs[i]).shValue)
        {
            AttributeValue value{};
            value.shValue = static_cast<int16_t>(values[i]);
            sm->set(idLeft, champs[i], value);
        }
    }
}

void mergeInstrumentDivisions(SoundfontManager *sm, EltID idDivLeft, EltID idDivRight)
{
    static const AttributeType averagedAttributes[] = {
        champ_initialAttenuation, champ_pan, champ_scaleTuning,
        champ_initialFilterFc, champ_initialFilterQ,
        champ_delayVolEnv, champ_attackVolEnv, champ_holdVolEnv, champ_decayVolEnv, champ_sustainVolEnv, champ_releaseVolEnv,
        champ_keynumToVolEnvHold, champ_keynumToVolEnvDecay,
        champ_delayModEnv, champ_attackModEnv, champ_holdModEnv, champ_decayModEnv, champ_sustainModEnv, champ_releaseModEnv,
        champ_keynumToModEnvHold, champ_keynumToModEnvDecay, champ_modEnvToPitch, champ_modEnvToFilterFc,
        champ_delayModLFO, champ_freqModLFO, champ_modLfoToPitch, champ_modLfoToFilterFc, champ_modLfoToVolume,
        champ_delayVibLFO, champ_freqVibLFO, champ_vibLfoToPitch,
        champ_chorusEffectsSend, champ_reverbEffectsSend
    };

    for (AttributeType champ : averagedAttributes)
    {
        if (!sm->isSet(idDivLeft, champ) && !sm->isSet(idDivRight, champ))
            continue;

        AttributeValue value{};
        value.shValue = static_cast<int16_t>(std::llround(
            0.5 * (getInstDivOrGlobalValue(sm, idDivLeft, champ).shValue +
                   getInstDivOrGlobalValue(sm, idDivRight, champ).shValue)));
        sm->set(idDivLeft, champ, value);
    }

    mergeSplitAttr(sm, idDivLeft, idDivRight, champ_startAddrsOffset, champ_startAddrsCoarseOffset, 32768);
    mergeSplitAttr(sm, idDivLeft, idDivRight, champ_endAddrsOffset, champ_endAddrsCoarseOffset, 32768);
    mergeSplitAttr(sm, idDivLeft, idDivRight, champ_startloopAddrsOffset, champ_startloopAddrsCoarseOffset, 32768);
    mergeSplitAttr(sm, idDivLeft, idDivRight, champ_endloopAddrsOffset, champ_endloopAddrsCoarseOffset, 32768);
    mergeSplitAttr(sm, idDivLeft, idDivRight, champ_fineTune, champ_coarseTune, 100);

    sm->remove(idDivRight);
}

std::string stripStereoCharsForMatch(const std::string &name)
{
    std::string out;
    out.reserve(name.size());
    for (char c : name)
    {
        if (c == '-' || c == '(' || c == ')' || c == ' ' || c == '|' ||
            c == '_' || c == ']' || c == '[' || c == '{' || c == '}')
            continue;
        out.push_back(c);
    }
    return out;
}

void disconnectStereoTarget(SoundfontManager *sm, EltID id)
{
    SFSampleLink type = sm->get(id, champ_sfSampleType).sfLinkValue;
    if (type != linkInvalid && type != monoSample && type != RomMonoSample)
    {
        uint16_t otherSample = sm->get(id, champ_wSampleLink).wValue;
        EltID otherID(elementSmpl, id.indexSf2, otherSample);
        if (sm->isValid(otherID))
        {
            AttributeValue value{};
            value.sfLinkValue = (type == RomLeftSample || type == RomRightSample || type == RomLinkedSample)
                                    ? RomMonoSample : monoSample;
            sm->set(otherID, champ_sfSampleType, value);
            value.wValue = 0;
            sm->set(otherID, champ_wSampleLink, value);
        }
    }
}

void updateLoopedSample(SoundfontManager *sm, EltID id, std::vector<float> data,
                        uint32_t startLoop, uint32_t endLoop, uint32_t crossfadeLength)
{
    data = SampleUtils::loopStep2(std::move(data), startLoop, endLoop, crossfadeLength, true);
    sm->setData(id, data);

    AttributeValue val{};
    val.dwValue = startLoop;
    sm->set(id, champ_dwStartLoop, val);
    val.dwValue = endLoop;
    sm->set(id, champ_dwEndLoop, val);
    val.dwValue = static_cast<uint32_t>(data.size());
    sm->set(id, champ_dwLength, val);
}

} // namespace

IdList expandLinkedSamples(SoundfontManager *sm, const IdList &selectedSamples)
{
    IdList result = selectedSamples;
    for (const EltID &id : selectedSamples)
    {
        if (id.typeElement == elementSmpl)
        {
            EltID linked;
            if (getLinkedSample(sm, id, linked) && !result.contains(linked))
                result.push_back(linked);
        }
    }
    return result;
}

// ---- ToolAutoLoop ----

ToolResult ToolAutoLoop::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &)
{
    if (!isCompatible(ids))
        return {false, false, "Select one or more samples first."};

    IdList expanded = expandLinkedSamples(sm, ids);
    std::set<int> processed;
    std::vector<std::string> failedNames;
    int loopedCount = 0;

    for (const EltID &id : expanded)
    {
        if (processed.count(id.indexElt))
            continue;
        processed.insert(id.indexElt);

        EltID id2 = id;
        bool withLink = false;
        if (getLinkedSample(sm, id, id2) && expanded.contains(id2))
        {
            withLink = true;
            processed.insert(id2.indexElt);
        }

        std::vector<float> vData = sm->getDataFloat(id);
        uint32_t rate1 = sm->get(id, champ_dwSampleRate).dwValue;
        uint32_t startLoop1 = sm->get(id, champ_dwStartLoop).dwValue;
        uint32_t endLoop1 = sm->get(id, champ_dwEndLoop).dwValue;
        uint32_t xfade1 = 0;
        bool ok1 = SampleUtils::loopStep1(vData, rate1, startLoop1, endLoop1, xfade1);

        if (withLink)
        {
            uint32_t rate2 = sm->get(id2, champ_dwSampleRate).dwValue;
            if (rate2 == rate1)
            {
                std::vector<float> vData2 = sm->getDataFloat(id2);
                uint32_t startLoop2 = sm->get(id2, champ_dwStartLoop).dwValue;
                uint32_t endLoop2 = sm->get(id2, champ_dwEndLoop).dwValue;
                uint32_t xfade2 = 0;
                bool ok2 = SampleUtils::loopStep1(vData2, rate2, startLoop2, endLoop2, xfade2);

                if (ok1 && !ok2)
                {
                    if (endLoop1 + 8 < vData2.size())
                    {
                        updateLoopedSample(sm, id2, std::move(vData2), startLoop1, endLoop1, xfade1);
                        ++loopedCount;
                    }
                    else
                        failedNames.push_back(sm->getQstr(id2, champ_name));
                }
                else if (!ok1 && ok2)
                {
                    if (endLoop2 + 8 < vData.size())
                    {
                        startLoop1 = startLoop2;
                        endLoop1 = endLoop2;
                        xfade1 = xfade2;
                        ok1 = true;
                    }
                    updateLoopedSample(sm, id2, std::move(vData2), startLoop2, endLoop2, xfade2);
                    ++loopedCount;
                }
                else if (!ok1 && !ok2)
                {
                    failedNames.push_back(sm->getQstr(id2, champ_name));
                }
                else
                {
                    if (endLoop1 < endLoop2)
                    {
                        if (endLoop2 + 8 < vData.size())
                        {
                            startLoop1 = startLoop2;
                            endLoop1 = endLoop2;
                            xfade1 = xfade2;
                        }
                        else
                        {
                            startLoop2 = startLoop1;
                            endLoop2 = endLoop1;
                            xfade2 = xfade1;
                        }
                    }
                    else
                    {
                        if (endLoop1 + 8 < vData2.size())
                        {
                            startLoop2 = startLoop1;
                            endLoop2 = endLoop1;
                            xfade2 = xfade1;
                        }
                        else
                        {
                            startLoop1 = startLoop2;
                            endLoop1 = endLoop2;
                            xfade1 = xfade2;
                        }
                    }
                    updateLoopedSample(sm, id2, std::move(vData2), startLoop2, endLoop2, xfade2);
                    ++loopedCount;
                }
            }
        }

        if (ok1)
        {
            updateLoopedSample(sm, id, std::move(vData), startLoop1, endLoop1, xfade1);
            ++loopedCount;
        }
        else
        {
            failedNames.push_back(sm->getQstr(id, champ_name));
        }
    }

    std::string msg = "Auto loop completed for " + std::to_string(loopedCount) + " sample(s).";
    if (!failedNames.empty())
    {
        msg += " Could not loop " + std::to_string(failedNames.size()) + " sample(s) (too short or turbulent): ";
        for (size_t i = 0; i < failedNames.size(); ++i)
        {
            if (i > 0) msg += ", ";
            msg += failedNames[i];
        }
        msg += ".";
    }
    return {true, loopedCount > 0, msg};
}

// ---- ToolAutoTune ----

namespace {

bool detectSamplePitch(SoundfontManager *sm, const EltID &id, int &outKey, int &outCorrection, float &outConfidence)
{
    outKey = -1;
    outCorrection = 0;
    outConfidence = -1.0f;
    const std::vector<float> data = sm->getDataFloat(id);
    if (data.empty())
        return false;

    const uint32_t rate = std::max<uint32_t>(8000, sm->get(id, champ_dwSampleRate).dwValue);
    const uint32_t startLoop = sm->get(id, champ_dwStartLoop).dwValue;
    const uint32_t endLoop = sm->get(id, champ_dwEndLoop).dwValue;
    std::vector<float> spectrum;
    int spectrumMax = -1;
    SoundAnalyzer::computePeaks(data, rate, startLoop, endLoop, spectrum, spectrumMax,
                                &outKey, &outCorrection, &outConfidence);
    if (outKey < 0 || outKey > 127 || outConfidence <= 0.0f)
        return false;
    outCorrection = std::clamp(outCorrection, -99, 99);
    return true;
}

bool applyPitchToSample(SoundfontManager *sm, const EltID &id, int key, int correction)
{
    bool changed = false;
    if (sm->get(id, champ_byOriginalPitch).bValue != static_cast<uint8_t>(key))
    {
        AttributeValue val{};
        val.bValue = static_cast<uint8_t>(key);
        sm->set(id, champ_byOriginalPitch, val);
        changed = true;
    }
    if (sm->get(id, champ_chPitchCorrection).cValue != static_cast<int8_t>(correction))
    {
        AttributeValue val{};
        val.cValue = static_cast<int8_t>(correction);
        sm->set(id, champ_chPitchCorrection, val);
        changed = true;
    }
    return changed;
}

} // namespace

ToolResult ToolAutoTune::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &)
{
    if (!isCompatible(ids))
        return {false, false, "Select one or more samples first."};

    IdList expanded = expandLinkedSamples(sm, ids);
    std::set<int> processed;
    int detectedCount = 0;
    bool anyModified = false;
    int lastKey = -1;
    int lastCorrection = 0;
    std::vector<std::string> failedNames;

    for (const EltID &id : expanded)
    {
        if (processed.count(id.indexElt))
            continue;
        processed.insert(id.indexElt);

        EltID id2 = id;
        bool withLink = false;
        if (getLinkedSample(sm, id, id2) && expanded.contains(id2))
        {
            withLink = true;
            processed.insert(id2.indexElt);
        }

        int key1 = -1, corr1 = 0;
        float conf1 = -1.0f;
        const bool ok1 = detectSamplePitch(sm, id, key1, corr1, conf1);

        int key2 = -1, corr2 = 0;
        float conf2 = -1.0f;
        const bool ok2 = withLink && detectSamplePitch(sm, id2, key2, corr2, conf2);

        int chosenKey = ok1 ? key1 : -1;
        int chosenCorr = ok1 ? corr1 : 0;
        if (ok2 && (!ok1 || conf2 > conf1))
        {
            chosenKey = key2;
            chosenCorr = corr2;
        }

        if (chosenKey < 0)
        {
            failedNames.push_back(sm->getQstr(id, champ_name));
            if (withLink)
                failedNames.push_back(sm->getQstr(id2, champ_name));
            continue;
        }

        anyModified |= applyPitchToSample(sm, id, chosenKey, chosenCorr);
        ++detectedCount;
        if (withLink)
        {
            anyModified |= applyPitchToSample(sm, id2, chosenKey, chosenCorr);
            ++detectedCount;
        }
        lastKey = chosenKey;
        lastCorrection = chosenCorr;
    }

    if (detectedCount == 0)
        return {false, false, "Could not detect a clear pitch for the selected sample(s)."};

    std::string msg;
    if (detectedCount <= 2 && lastKey >= 0)
    {
        static const char *const kNoteNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        const std::string keyName = std::string(kNoteNames[lastKey % 12]) + std::to_string((lastKey / 12) - 1);
        msg = "Auto-tuned pitch: Root Key " + keyName + " (" + std::to_string(lastKey) + "), Correction " +
              (lastCorrection >= 0 ? "+" : "") + std::to_string(lastCorrection) + " cents.";
    }
    else
    {
        msg = "Auto-tuned pitch for " + std::to_string(detectedCount) + " sample(s).";
    }
    if (!failedNames.empty())
    {
        msg += " No clear pitch for " + std::to_string(failedNames.size()) + " sample(s).";
    }
    return {true, anyModified, msg};
}

// ---- ToolTrim ----

std::vector<ToolParamDef> ToolTrim::parameters() const
{
    return {
        {"trim_start", "Trim leading silence", "Remove silence before note onset.", ToolParamType::Bool, 0, 0, 1, 1, 0, true, {}},
        {"end_mode", "End trimming mode", "How to handle samples after the sound or loop.", ToolParamType::Choice, 1, 0, 2, 1, 0, false,
         {"Trim at loop end", "Trim trailing silence", "Keep sample end"}},
        {"auto_threshold", "Automatic threshold", "Detect noise floor automatically instead of using a fixed dB threshold.", ToolParamType::Bool, 0, 0, 1, 1, 0, true, {}},
        {"threshold_db", "Threshold (dB)", "Manual silence threshold when automatic threshold is disabled.", ToolParamType::Double, -60.0, -120.0, 0.0, 1.0, 1, false, {}}
    };
}

ToolResult ToolTrim::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params)
{
    if (!isCompatible(ids))
        return {false, false, "Select one or more samples first."};

    IdList expanded = expandLinkedSamples(sm, ids);
    if (expanded.empty())
        return {false, false, "No samples selected."};

    bool trimStartFlag = params.getBool("trim_start", true);
    int endMode = params.getChoice("end_mode", 1);
    bool autoThresh = params.getBool("auto_threshold", true);
    double threshold = autoThresh ? SampleTrimming::AUTOMATIC_THRESHOLD : params.getDouble("threshold_db", -60.0);

    auto divisions = SampleTrimming::getDivisionsBySample(sm, expanded[0].indexSf2);
    std::set<int> notContinuouslyLooped;
    for (const auto &kv : divisions)
    {
        for (const EltID &idDiv : kv.second)
        {
            int mode = 0;
            EltID idInst(elementInst, idDiv.indexSf2, idDiv.indexElt);
            if (sm->isSet(idDiv, champ_sampleModes))
                mode = sm->get(idDiv, champ_sampleModes).wValue;
            else if (sm->isSet(idInst, champ_sampleModes))
                mode = sm->get(idInst, champ_sampleModes).wValue;
            if (mode != 1)
            {
                notContinuouslyLooped.insert(kv.first);
                break;
            }
        }
    }

    std::set<int> processed;
    std::vector<std::string> keptAfterLoop;
    int trimmedCount = 0;

    for (const EltID &id : expanded)
    {
        if (processed.count(id.indexElt))
            continue;
        processed.insert(id.indexElt);

        IdList pairIds(id);
        EltID id2;
        if (getLinkedSample(sm, id, id2) && expanded.contains(id2))
        {
            processed.insert(id2.indexElt);
            pairIds.push_back(id2);
        }

        if (endMode == 0) // END_LOOP
        {
            for (const EltID &idSmpl : pairIds)
            {
                if (!SampleTrimming::hasDataAfterLoop(sm, idSmpl))
                    continue;
                if (notContinuouslyLooped.count(idSmpl.indexElt))
                {
                    keptAfterLoop.push_back(sm->getQstr(idSmpl, champ_name));
                    continue;
                }
                uint32_t removed = SampleTrimming::trimToLoop(sm, idSmpl);
                if (divisions.count(idSmpl.indexElt))
                    SampleTrimming::updateEndOffsets(sm, divisions[idSmpl.indexElt], removed);
                if (removed > 0)
                    ++trimmedCount;
            }
        }
        else if (endMode == 1) // END_BLANK
        {
            std::vector<uint32_t> removed = SampleTrimming::trimEnd(sm, pairIds, threshold);
            for (size_t i = 0; i < pairIds.size() && i < removed.size(); ++i)
            {
                if (divisions.count(pairIds[i].indexElt))
                    SampleTrimming::updateEndOffsets(sm, divisions[pairIds[i].indexElt], removed[i]);
                if (removed[i] > 0)
                    ++trimmedCount;
            }
        }

        if (trimStartFlag)
        {
            uint32_t removed = SampleTrimming::trimStart(sm, pairIds, threshold);
            for (const EltID &idSmpl : pairIds)
            {
                if (divisions.count(idSmpl.indexElt))
                    SampleTrimming::updateStartOffsets(sm, divisions[idSmpl.indexElt], removed);
            }
            if (removed > 0)
                ++trimmedCount;
        }
    }

    std::string msg = "Trimmed " + std::to_string(trimmedCount) + " sample segment(s).";
    if (!keptAfterLoop.empty())
        msg += " Data after loop end was preserved for " + std::to_string(keptAfterLoop.size()) + " non-looping sample(s).";
    return {true, trimmedCount > 0, msg};
}

// ---- ToolChangeVolume ----

std::vector<ToolParamDef> ToolChangeVolume::parameters() const
{
    return {
        {"mode", "Mode", "Select how sample gain is modified.", ToolParamType::Choice, 2, 0, 2, 1, 0, false,
         {"Add gain (dB)", "Multiply by factor", "Normalize peak (%)"}},
        {"add_db", "Gain change (dB)", "Gain offset in decibels for Add gain mode.", ToolParamType::Double, 0.0, -50.0, 50.0, 0.5, 2, false, {}},
        {"multiply", "Multiplier", "Linear amplitude factor for Multiply mode.", ToolParamType::Double, 1.0, 0.01, 100.0, 0.1, 3, false, {}},
        {"normalize_percent", "Target peak (%)", "Target peak percentage of full scale for Normalize mode.", ToolParamType::Double, 95.0, 1.0, 100.0, 1.0, 1, false, {}}
    };
}

ToolResult ToolChangeVolume::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params)
{
    if (!isCompatible(ids))
        return {false, false, "Select one or more samples first."};

    IdList expanded = expandLinkedSamples(sm, ids);
    int mode = params.getChoice("mode", 2);
    double addDb = params.getDouble("add_db", 0.0);
    double mult = params.getDouble("multiply", 1.0);
    double normPct = params.getDouble("normalize_percent", 95.0);

    int count = 0;
    for (const EltID &id : expanded)
    {
        std::vector<float> vData = sm->getDataFloat(id);
        float appliedDb = 0.0f;
        switch (mode)
        {
        case 0:
            vData = SampleUtils::multiply(std::move(vData), static_cast<float>(std::pow(10.0, addDb / 20.0)), appliedDb);
            break;
        case 1:
            vData = SampleUtils::multiply(std::move(vData), static_cast<float>(mult), appliedDb);
            break;
        case 2:
            vData = SampleUtils::normalize(std::move(vData), static_cast<float>(normPct / 100.0), appliedDb);
            break;
        default:
            return {false, false, "Unknown volume mode."};
        }
        sm->setData(id, vData);
        ++count;
    }

    return {true, count > 0, "Adjusted volume on " + std::to_string(count) + " sample(s)."};
}

// ---- ToolLoopCrossfade ----

std::vector<ToolParamDef> ToolLoopCrossfade::parameters() const
{
    return {
        {"duration_ms", "Crossfade duration (ms)", "Crossfade window length before the loop end.", ToolParamType::Int, 200, 1, 10000, 10, 0, false, {}}
    };
}

ToolResult ToolLoopCrossfade::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params)
{
    if (!isCompatible(ids))
        return {false, false, "Select one or more samples first."};

    IdList expanded = expandLinkedSamples(sm, ids);
    int durationMs = std::max(1, params.getInt("duration_ms", 200));
    int count = 0;

    for (const EltID &id : expanded)
    {
        uint32_t loopStart = sm->get(id, champ_dwStartLoop).dwValue;
        uint32_t loopEnd = sm->get(id, champ_dwEndLoop).dwValue;
        if (loopStart >= loopEnd)
            continue;

        uint32_t sampleRate = sm->get(id, champ_dwSampleRate).dwValue;
        uint32_t xfadeLen = static_cast<uint32_t>((static_cast<uint64_t>(durationMs) * sampleRate) / 1000ULL);
        if (xfadeLen > loopStart)
            xfadeLen = loopStart;
        if (xfadeLen == 0)
            continue;

        std::vector<float> vData = sm->getDataFloat(id);
        vData = SampleUtils::loopStep2(std::move(vData), loopStart, loopEnd, xfadeLen, false);
        sm->setData(id, vData);
        ++count;
    }

    return {true, count > 0, "Applied loop crossfade to " + std::to_string(count) + " looped sample(s)."};
}

// ---- ToolTransposeSample ----

std::vector<ToolParamDef> ToolTransposeSample::parameters() const
{
    return {
        {"semitones", "Pitch shift (semitones)", "Resample shift in semitones (positive raises pitch, negative lowers).", ToolParamType::Double, 0.0, -36.0, 36.0, 1.0, 2, false, {}}
    };
}

ToolResult ToolTransposeSample::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params)
{
    if (!isCompatible(ids))
        return {false, false, "Select one or more samples first."};

    IdList expanded = expandLinkedSamples(sm, ids);
    double semi = params.getDouble("semitones", 0.0);
    if (std::abs(semi) < 1e-6)
        return {true, false, "Pitch shift is 0 semitones; no changes applied."};

    int count = 0;
    for (const EltID &id : expanded)
    {
        std::vector<float> vData = sm->getDataFloat(id);
        double echInit = static_cast<double>(sm->get(id, champ_dwSampleRate).dwValue);
        double echFinal = echInit / std::pow(2.0, semi / 12.0);
        vData = SampleUtils::resampleMono(vData, echInit, echFinal);
        sm->setData(id, vData);

        AttributeValue val{};
        val.dwValue = static_cast<uint32_t>(vData.size());
        sm->set(id, champ_dwLength, val);

        uint32_t startLoop = sm->get(id, champ_dwStartLoop).dwValue;
        val.dwValue = static_cast<uint32_t>((static_cast<int64_t>(startLoop) * echFinal) / echInit);
        sm->set(id, champ_dwStartLoop, val);

        uint32_t endLoop = sm->get(id, champ_dwEndLoop).dwValue;
        val.dwValue = static_cast<uint32_t>((static_cast<int64_t>(endLoop) * echFinal) / echInit);
        sm->set(id, champ_dwEndLoop, val);

        int deltaPitch = static_cast<int>(std::llround(semi));
        int deltaCorrection = static_cast<int>(std::llround(100.0 * (semi - deltaPitch)));
        int newPitch = sm->get(id, champ_byOriginalPitch).bValue + deltaPitch;
        int newCorrection = sm->get(id, champ_chPitchCorrection).cValue + deltaCorrection;
        while (newCorrection < -50) { newCorrection += 100; newPitch -= 1; }
        while (newCorrection > 50) { newCorrection -= 100; newPitch += 1; }
        if (newPitch < 0) { newPitch = 0; newCorrection = 0; }
        if (newPitch > 127) { newPitch = 127; newCorrection = 0; }

        val.bValue = static_cast<uint8_t>(newPitch);
        sm->set(id, champ_byOriginalPitch, val);
        val.shValue = static_cast<int8_t>(newCorrection);
        sm->set(id, champ_chPitchCorrection, val);
        ++count;
    }

    return {true, count > 0, "Transposed " + std::to_string(count) + " sample(s)."};
}

// ---- ToolBalanceAdjustment ----

ToolResult ToolBalanceAdjustment::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &)
{
    if (!isCompatible(ids))
        return {false, false, "Select one or more stereo samples first."};

    IdList expanded = expandLinkedSamples(sm, ids);
    std::set<int> processed;
    int balancedPairs = 0;
    int monoSkipped = 0;

    for (const EltID &id : expanded)
    {
        if (processed.count(id.indexElt))
            continue;
        processed.insert(id.indexElt);

        EltID id2;
        if (!getLinkedSample(sm, id, id2))
        {
            ++monoSkipped;
            continue;
        }
        processed.insert(id2.indexElt);

        std::vector<float> vData1 = sm->getDataFloat(id);
        std::vector<float> vData2 = sm->getDataFloat(id2);
        uint32_t length = static_cast<uint32_t>(std::min(vData1.size(), vData2.size()));
        if (length == 0)
            continue;

        uint32_t start = 0, end = length;
        if (sm->get(id, champ_dwStartLoop).dwValue < sm->get(id, champ_dwEndLoop).dwValue)
        {
            start = sm->get(id, champ_dwStartLoop).dwValue;
            end = sm->get(id, champ_dwEndLoop).dwValue;
        }
        else if (sm->get(id2, champ_dwStartLoop).dwValue < sm->get(id2, champ_dwEndLoop).dwValue)
        {
            start = sm->get(id2, champ_dwStartLoop).dwValue;
            end = sm->get(id2, champ_dwEndLoop).dwValue;
        }
        else
        {
            std::vector<float> mix(length);
            for (uint32_t i = 0; i < length; ++i)
                mix[i] = 0.5f * (std::abs(vData1[i]) + std::abs(vData2[i]));
            SampleUtils::findSteadyPart(mix, sm->get(id, champ_dwSampleRate).dwValue, start, end);
        }
        end = std::min(end, length);
        if (end <= start)
        {
            start = 0;
            end = length;
        }

        float rms1 = SampleUtils::rms(vData1.data() + start, end - start);
        float rms2 = SampleUtils::rms(vData2.data() + start, end - start);
        if (rms1 <= 0.0f || rms2 <= 0.0f)
            continue;

        float meanRms = std::sqrt(rms1 * rms2);
        float gain1 = 0.0f, gain2 = 0.0f;
        vData1 = SampleUtils::multiply(std::move(vData1), meanRms / rms1, gain1);
        vData2 = SampleUtils::multiply(std::move(vData2), meanRms / rms2, gain2);
        sm->setData(id, vData1);
        sm->setData(id2, vData2);
        ++balancedPairs;
    }

    std::string msg = "Balanced " + std::to_string(balancedPairs) + " stereo pair(s).";
    if (monoSkipped > 0)
        msg += " Skipped " + std::to_string(monoSkipped) + " mono sample(s).";
    return {true, balancedPairs > 0, msg};
}

// ---- ToolFrequencyFilter ----

std::vector<ToolParamDef> ToolFrequencyFilter::parameters() const
{
    return {
        {"high_pass_hz", "High-pass cutoff (Hz, 0 = off)", "Attenuates frequencies below this cutoff.", ToolParamType::Double, 0.0, 0.0, 22000.0, 10.0, 1, false, {}},
        {"low_pass_hz", "Low-pass cutoff (Hz, 0 = off)", "Attenuates frequencies above this cutoff.", ToolParamType::Double, 8000.0, 0.0, 22000.0, 100.0, 1, false, {}},
        {"order", "Filter order", "Slope steepness (1 to 8).", ToolParamType::Int, 4, 1, 8, 1, 0, false, {}}
    };
}

ToolResult ToolFrequencyFilter::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params)
{
    if (!isCompatible(ids))
        return {false, false, "Select one or more samples first."};

    double hpHz = std::max(0.0, params.getDouble("high_pass_hz", 0.0));
    double lpHz = std::max(0.0, params.getDouble("low_pass_hz", 8000.0));
    int order = std::clamp(params.getInt("order", 4), 1, 8);
    if (hpHz <= 0.0 && lpHz <= 0.0)
        return {true, false, "Both cutoffs are 0 Hz; no filtering applied."};

    IdList expanded = expandLinkedSamples(sm, ids);
    int count = 0;
    for (const EltID &id : expanded)
    {
        std::vector<float> vData = sm->getDataFloat(id);
        double sampleRate = static_cast<double>(sm->get(id, champ_dwSampleRate).dwValue);
        vData = SampleUtils::bandFilter(vData, sampleRate, lpHz, hpHz, order);
        sm->setData(id, vData);
        ++count;
    }

    return {true, count > 0, "Filtered " + std::to_string(count) + " sample(s)."};
}

// ---- ToolMonoConversion ----

std::vector<ToolParamDef> ToolMonoConversion::parameters() const
{
    return {
        {"mode", "Downmix mode", "How left and right channels are combined into mono.", ToolParamType::Choice, 1, 0, 4, 1, 0, false,
         {"Sum (L + R)", "Average ((L + R) / 2)", "Constant power (0.707 * (L + R))", "Keep Left channel only", "Keep Right channel only"}},
        {"merge_divisions", "Merge stereo instrument divisions", "Combine matching left and right instrument zones.", ToolParamType::Bool, 0, 0, 1, 1, 0, true, {}}
    };
}

ToolResult ToolMonoConversion::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params)
{
    if (!isCompatible(ids))
        return {false, false, "Select one or more stereo samples first."};

    int mode = std::clamp(params.getChoice("mode", 1), 0, 4);
    bool mergeDivs = params.getBool("merge_divisions", true);

    std::set<int> processed;
    int convertedCount = 0;
    int rateMismatchCount = 0;
    int clippedCount = 0;

    for (const EltID &id : ids)
    {
        if (processed.count(id.indexElt))
            continue;
        processed.insert(id.indexElt);

        EltID idLinked;
        if (!getLinkedSample(sm, id, idLinked))
            continue;
        processed.insert(idLinked.indexElt);

        EltID idLeft = id;
        EltID idRight = idLinked;
        SFSampleLink type = sm->get(id, champ_sfSampleType).sfLinkValue;
        if (type == rightSample || type == RomRightSample)
        {
            idLeft = idLinked;
            idRight = id;
        }

        EltID idKept = (mode == 4 ? idRight : idLeft);
        EltID idRemoved = (mode == 4 ? idLeft : idRight);
        std::string monoName = SampleUtils::deriveStereoBaseName(sm->getQstr(idLeft, champ_name), sm->getQstr(idRight, champ_name));

        if (mode < 3)
        {
            if (sm->get(idLeft, champ_dwSampleRate).dwValue != sm->get(idRight, champ_dwSampleRate).dwValue)
            {
                ++rateMismatchCount;
                continue;
            }

            float factor = 1.0f;
            if (mode == 1)
                factor = 0.5f;
            else if (mode == 2)
                factor = static_cast<float>(kInvSqrt2);

            std::vector<float> vLeft = sm->getDataFloat(idLeft);
            std::vector<float> vRight = sm->getDataFloat(idRight);
            size_t maxLen = std::max(vLeft.size(), vRight.size());
            std::vector<float> vMix(maxLen, 0.0f);
            bool clipped = false;
            for (size_t i = 0; i < maxLen; ++i)
            {
                float l = (i < vLeft.size()) ? vLeft[i] : 0.0f;
                float r = (i < vRight.size()) ? vRight[i] : 0.0f;
                vMix[i] = factor * (l + r);
                if (vMix[i] > 1.0f || vMix[i] < -1.0f)
                    clipped = true;
            }
            if (clipped)
                ++clippedCount;

            sm->setData(idKept, vMix);
            if (vMix.size() != vLeft.size())
            {
                AttributeValue val{};
                val.dwValue = static_cast<uint32_t>(vMix.size());
                sm->set(idKept, champ_dwLength, val);
            }
        }

        SFSampleLink keptType = sm->get(idKept, champ_sfSampleType).sfLinkValue;
        AttributeValue val{};
        val.sfLinkValue = (keptType == RomLeftSample || keptType == RomRightSample || keptType == RomLinkedSample)
                              ? RomMonoSample : monoSample;
        sm->set(idKept, champ_sfSampleType, val);
        val.wValue = 0;
        sm->set(idKept, champ_wSampleLink, val);
        if (sm->getQstr(idKept, champ_name) != monoName)
            sm->set(idKept, champ_name, monoName);

        // Update instruments referencing either channel
        EltID idInst(elementInst, idLeft.indexSf2);
        for (int instElt : sm->getSiblings(idInst))
        {
            std::vector<EltID> leftDivs, rightDivs;
            EltID idDiv(elementInstSmpl, idLeft.indexSf2, instElt);
            for (int divElt : sm->getSiblings(idDiv))
            {
                idDiv.indexElt2 = divElt;
                int smplId = sm->get(idDiv, champ_sampleID).wValue;
                if (smplId == idLeft.indexElt)
                    leftDivs.push_back(idDiv);
                else if (smplId == idRight.indexElt)
                    rightDivs.push_back(idDiv);
            }

            if (mergeDivs && !leftDivs.empty() && !rightDivs.empty())
            {
                for (const EltID &lDiv : leftDivs)
                {
                    RangesType kL = getInstDivOrGlobalValue(sm, lDiv, champ_keyRange).rValue;
                    RangesType vL = getInstDivOrGlobalValue(sm, lDiv, champ_velRange).rValue;
                    for (size_t rIdx = 0; rIdx < rightDivs.size(); ++rIdx)
                    {
                        RangesType kR = getInstDivOrGlobalValue(sm, rightDivs[rIdx], champ_keyRange).rValue;
                        RangesType vR = getInstDivOrGlobalValue(sm, rightDivs[rIdx], champ_velRange).rValue;
                        if (kL.byLo == kR.byLo && kL.byHi == kR.byHi && vL.byLo == vR.byLo && vL.byHi == vR.byHi)
                        {
                            mergeInstrumentDivisions(sm, lDiv, rightDivs[rIdx]);
                            rightDivs.erase(rightDivs.begin() + static_cast<ptrdiff_t>(rIdx));
                            break;
                        }
                    }
                }
            }

            AttributeValue smplVal{};
            smplVal.wValue = static_cast<uint16_t>(idKept.indexElt);
            for (EltID d : leftDivs)
                if (sm->isValid(d) && sm->get(d, champ_sampleID).wValue != smplVal.wValue)
                    sm->set(d, champ_sampleID, smplVal);
            for (EltID d : rightDivs)
                if (sm->isValid(d) && sm->get(d, champ_sampleID).wValue != smplVal.wValue)
                    sm->set(d, champ_sampleID, smplVal);
        }

        sm->remove(idRemoved);
        ++convertedCount;
    }

    if (convertedCount == 0 && rateMismatchCount == 0)
        return {false, false, "No stereo samples found in the selection."};

    std::string msg = "Converted " + std::to_string(convertedCount) + " stereo pair(s) to mono.";
    if (rateMismatchCount > 0)
        msg += " Skipped " + std::to_string(rateMismatchCount) + " pair(s) due to mismatched sample rates.";
    if (clippedCount > 0)
        msg += " Warning: clipping occurred on " + std::to_string(clippedCount) + " sample(s).";
    return {true, convertedCount > 0, msg};
}

// ---- ToolLinkStereo ----

ToolResult ToolLinkStereo::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &)
{
    if (!isCompatible(ids) || ids.empty())
        return {false, false, "Select two or more samples first."};

    int sf2Idx = ids[0].indexSf2;
    struct Candidate { int id; std::string base; bool isRight; };
    std::vector<Candidate> pool;
    EltID scanParent(elementSmpl, sf2Idx);
    for (int idx : sm->getSiblings(scanParent))
    {
        std::string raw = stripStereoCharsForMatch(sm->getQstr(EltID(elementSmpl, sf2Idx, idx), champ_name));
        if (raw.empty())
            continue;
        std::string tail = Utils::toLowerAscii(raw.substr(raw.size() - 1));
        if (tail == "l" || tail == "r")
            pool.push_back({idx, raw.substr(0, raw.size() - 1), tail == "r"});
    }

    std::set<int> processed;
    int linkedPairs = 0;
    for (const EltID &id : ids)
    {
        if (processed.count(id.indexElt))
            continue;
        auto itSelf = std::find_if(pool.begin(), pool.end(), [&](const Candidate &c) { return c.id == id.indexElt; });
        if (itSelf == pool.end())
            continue;

        bool wantRight = !itSelf->isRight;
        std::string base = itSelf->base;
        auto itOther = std::find_if(pool.begin(), pool.end(), [&](const Candidate &c) {
            return c.id != id.indexElt && !processed.count(c.id) && c.base == base && c.isRight == wantRight;
        });
        if (itOther == pool.end())
            continue;

        EltID left = wantRight ? id : EltID(elementSmpl, sf2Idx, itOther->id);
        EltID right = wantRight ? EltID(elementSmpl, sf2Idx, itOther->id) : id;
        disconnectStereoTarget(sm, left);
        disconnectStereoTarget(sm, right);

        AttributeValue val{};
        val.sfLinkValue = leftSample;
        sm->set(left, champ_sfSampleType, val);
        val.wValue = static_cast<uint16_t>(right.indexElt);
        sm->set(left, champ_wSampleLink, val);

        val.sfLinkValue = rightSample;
        sm->set(right, champ_sfSampleType, val);
        val.wValue = static_cast<uint16_t>(left.indexElt);
        sm->set(right, champ_wSampleLink, val);

        processed.insert(left.indexElt);
        processed.insert(right.indexElt);
        ++linkedPairs;
    }

    return {true, linkedPairs > 0, "Linked " + std::to_string(linkedPairs) + " stereo sample pair(s)."};
}

// ---- ToolUnlinkStereo ----

ToolResult ToolUnlinkStereo::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &)
{
    if (!isCompatible(ids))
        return {false, false, "Select one or more samples first."};

    int unlinked = 0;
    for (const EltID &id : ids)
    {
        SFSampleLink t = sm->get(id, champ_sfSampleType).sfLinkValue;
        if (t != monoSample && t != RomMonoSample && t != linkInvalid)
        {
            disconnectStereoTarget(sm, id);
            AttributeValue val{};
            val.sfLinkValue = (t == RomLeftSample || t == RomRightSample || t == RomLinkedSample)
                                  ? RomMonoSample : monoSample;
            sm->set(id, champ_sfSampleType, val);
            val.wValue = 0;
            sm->set(id, champ_wSampleLink, val);
            ++unlinked;
        }
    }

    return {true, unlinked > 0, "Unlinked " + std::to_string(unlinked) + " sample(s) to mono."};
}

void registerSampleTools(std::vector<std::unique_ptr<ITool>> &out)
{
    out.push_back(std::make_unique<ToolAutoLoop>());
    out.push_back(std::make_unique<ToolAutoTune>());
    out.push_back(std::make_unique<ToolTrim>());
    out.push_back(std::make_unique<ToolChangeVolume>());
    out.push_back(std::make_unique<ToolLoopCrossfade>());
    out.push_back(std::make_unique<ToolTransposeSample>());
    out.push_back(std::make_unique<ToolBalanceAdjustment>());
    out.push_back(std::make_unique<ToolFrequencyFilter>());
    out.push_back(std::make_unique<ToolMonoConversion>());
    out.push_back(std::make_unique<ToolLinkStereo>());
    out.push_back(std::make_unique<ToolUnlinkStereo>());
}

} // namespace Tools
