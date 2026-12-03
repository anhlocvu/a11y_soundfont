/***************************************************************************
**  a11y_soundfont - Pure C++17 Batch Binding & Delete Helpers            **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#include "soundfontbinder.h"
#include "division.h"
#include "instprst.h"
#include "sampleutils.h"
#include "smpl.h"
#include "soundfont.h"
#include "soundfontmanager.h"
#include "soundfonts.h"
#include <algorithm>
#include <vector>

namespace
{
int deletePriority(ElementType type)
{
    switch (type)
    {
    case elementPrstInst: return 0;
    case elementInstSmpl: return 1;
    case elementPrst:     return 2;
    case elementInst:     return 3;
    case elementSmpl:     return 4;
    default:              return 99;
    }
}

bool isDeletableType(ElementType type)
{
    return type == elementSmpl || type == elementInst ||
           type == elementInstSmpl || type == elementPrst ||
           type == elementPrstInst;
}

bool hasValidPositiveIndices(const EltID &id)
{
    if (id.indexSf2 < 0 || id.indexElt < 0)
        return false;
    if ((id.typeElement == elementInstSmpl || id.typeElement == elementPrstInst) && id.indexElt2 < 0)
        return false;
    return true;
}

bool isLeftChannelType(SFSampleLink link)
{
    return link == leftSample || link == RomLeftSample;
}

bool isRightChannelType(SFSampleLink link)
{
    return link == rightSample || link == RomRightSample;
}

bool isLinkedChannelType(SFSampleLink link)
{
    return link == linkedSample || link == RomLinkedSample;
}

bool isStereoCandidateType(SFSampleLink link)
{
    return isLeftChannelType(link) || isRightChannelType(link) || isLinkedChannelType(link);
}

RangesType effectiveRange(Division * div, Division * globalDiv, AttributeType champ)
{
    if (div != nullptr && div->isSet(champ))
        return div->getGen(champ).rValue;
    if (globalDiv != nullptr && globalDiv->isSet(champ))
        return globalDiv->getGen(champ).rValue;
    return RangesType{0, 127};
}

bool rangesEqual(const RangesType &a, const RangesType &b)
{
    return a.byLo == b.byLo && a.byHi == b.byHi;
}
} // namespace

namespace SoundfontBinder
{

BatchBindResult bindSamplesToInstrument(SoundfontManager * sm,
                                        int sf2Index,
                                        const IdList &sampleIds,
                                        int targetInstIndex,
                                        bool commitUndo)
{
    BatchBindResult res;
    if (sm == nullptr || sf2Index < 0 || targetInstIndex < 0 || sampleIds.empty())
    {
        res.message = (targetInstIndex < 0 && !sampleIds.empty())
            ? "Target Instrument is no longer valid."
            : "Select one or more Samples first to bind to an Instrument.";
        return res;
    }

    for (const EltID &id : sampleIds)
    {
        if (id.typeElement != elementSmpl || id.indexSf2 != sf2Index || !hasValidPositiveIndices(id))
        {
            res.message = "Select only valid Samples to bind to an Instrument (press Escape to clear selection).";
            return res;
        }
    }

    EltID instId(elementInst, sf2Index, targetInstIndex);
    if (!sm->isValid(instId))
    {
        res.message = "Target Instrument is no longer valid.";
        return res;
    }

    IdList copy = sampleIds;
    IdList uniqueSamples = copy.getSelectedIds(elementSmpl);
    for (EltID smplId : uniqueSamples)
    {
        if (!sm->isValid(smplId))
            continue;
        const int divIdx = sm->add(EltID(elementInstSmpl, sf2Index, targetInstIndex));
        if (divIdx >= 0)
        {
            EltID divId(elementInstSmpl, sf2Index, targetInstIndex, divIdx);
            AttributeValue val{};
            val.wValue = static_cast<uint16_t>(smplId.indexElt);
            sm->set(divId, champ_sampleID, val);

            const SFSampleLink linkType = sm->get(smplId, champ_sfSampleType).sfLinkValue;
            if (linkType == leftSample || linkType == RomLeftSample)
            {
                AttributeValue panVal{};
                panVal.shValue = -500;
                sm->set(divId, champ_pan, panVal);
            }
            else if (linkType == rightSample || linkType == RomRightSample)
            {
                AttributeValue panVal{};
                panVal.shValue = 500;
                sm->set(divId, champ_pan, panVal);
            }

            res.createdZones.push_back(divId);
            ++res.boundCount;
        }
    }

    if (res.boundCount > 0)
    {
        if (commitUndo)
            sm->endEditing("instrument:bind_sample");
        res.success = true;
        res.message = res.boundCount == 1
            ? "Bound 1 sample to instrument."
            : "Bound " + std::to_string(res.boundCount) + " samples to instrument.";
    }
    else
    {
        res.message = "No valid samples were bound.";
    }
    return res;
}

BatchBindResult bindInstrumentsToPreset(SoundfontManager * sm,
                                        int sf2Index,
                                        const IdList &instIds,
                                        int targetPrstIndex,
                                        bool commitUndo)
{
    BatchBindResult res;
    if (sm == nullptr || sf2Index < 0 || targetPrstIndex < 0 || instIds.empty())
    {
        res.message = (targetPrstIndex < 0 && !instIds.empty())
            ? "Target Preset is no longer valid."
            : "Select one or more Instruments first to bind to a Preset.";
        return res;
    }

    for (const EltID &id : instIds)
    {
        if (id.typeElement != elementInst || id.indexSf2 != sf2Index || !hasValidPositiveIndices(id))
        {
            res.message = "Select only valid Instruments to bind to a Preset (press Escape to clear selection).";
            return res;
        }
    }

    EltID prstId(elementPrst, sf2Index, targetPrstIndex);
    if (!sm->isValid(prstId))
    {
        res.message = "Target Preset is no longer valid.";
        return res;
    }

    IdList copy = instIds;
    IdList uniqueInsts = copy.getSelectedIds(elementInst);
    for (EltID instId : uniqueInsts)
    {
        if (!sm->isValid(instId))
            continue;
        const int divIdx = sm->add(EltID(elementPrstInst, sf2Index, targetPrstIndex));
        if (divIdx >= 0)
        {
            EltID divId(elementPrstInst, sf2Index, targetPrstIndex, divIdx);
            AttributeValue val{};
            val.wValue = static_cast<uint16_t>(instId.indexElt);
            sm->set(divId, champ_instrument, val);
            res.createdZones.push_back(divId);
            ++res.boundCount;
        }
    }

    if (res.boundCount > 0)
    {
        if (commitUndo)
            sm->endEditing("preset:bind_instrument");
        res.success = true;
        res.message = res.boundCount == 1
            ? "Bound 1 instrument to preset."
            : "Bound " + std::to_string(res.boundCount) + " instruments to preset.";
    }
    else
    {
        res.message = "No valid instruments were bound.";
    }
    return res;
}

BatchDeleteResult deleteElements(SoundfontManager * sm,
                                 const IdList &ids,
                                 bool commitUndo)
{
    BatchDeleteResult res;
    if (sm == nullptr || ids.empty())
    {
        res.message = "Only Samples, Instruments, Presets, or Zones can be deleted.";
        return res;
    }

    std::vector<EltID> ordered;
    for (const EltID &id : ids)
    {
        if (isDeletableType(id.typeElement) &&
            hasValidPositiveIndices(id) &&
            std::find(ordered.begin(), ordered.end(), id) == ordered.end())
        {
            ordered.push_back(id);
        }
    }

    if (ordered.empty())
    {
        res.message = "Only Samples, Instruments, Presets, or Zones can be deleted.";
        return res;
    }

    std::stable_sort(ordered.begin(), ordered.end(), [](const EltID &a, const EltID &b) {
        return deletePriority(a.typeElement) < deletePriority(b.typeElement);
    });

    for (EltID id : ordered)
    {
        if (!sm->isValid(id))
            continue;
        int msg = 1;
        sm->remove(id, &msg);
        if (msg != 1)
            ++res.skippedReferencedCount;
        else
            ++res.deletedCount;
    }

    if (res.deletedCount > 0 && commitUndo)
        sm->endEditing("element:delete");

    if (res.deletedCount > 0 && res.skippedReferencedCount > 0)
    {
        res.message = "Deleted " + std::to_string(res.deletedCount) +
                      " element(s); skipped " + std::to_string(res.skippedReferencedCount) +
                      " referenced item(s).";
    }
    else if (res.deletedCount > 0)
    {
        res.message = res.deletedCount == 1
            ? "Element deleted."
            : "Deleted " + std::to_string(res.deletedCount) + " elements.";
    }
    else if (res.skippedReferencedCount > 0)
    {
        res.message = "Cannot delete element(s) because they are still referenced by another item.";
    }
    else
    {
        res.message = "Nothing to delete.";
    }
    return res;
}

bool resolveMutualStereoSamplePair(Soundfont * sf, int sampleIdx, int &outLeftIdx, int &outRightIdx)
{
    if (sf == nullptr || sampleIdx < 0)
        return false;
    Smpl * sA = sf->getSample(sampleIdx);
    if (sA == nullptr || sA->isHidden() || !isStereoCandidateType(sA->_sfSampleType))
        return false;

    const int partnerIdx = static_cast<int>(sA->_wSampleLink);
    if (partnerIdx == sampleIdx || partnerIdx < 0)
        return false;

    Smpl * sB = sf->getSample(partnerIdx);
    if (sB == nullptr || sB->isHidden() || !isStereoCandidateType(sB->_sfSampleType))
        return false;
    if (static_cast<int>(sB->_wSampleLink) != sampleIdx)
        return false;

    if (isLeftChannelType(sA->_sfSampleType) && isRightChannelType(sB->_sfSampleType))
    {
        outLeftIdx = sampleIdx;
        outRightIdx = partnerIdx;
        return true;
    }
    if (isRightChannelType(sA->_sfSampleType) && isLeftChannelType(sB->_sfSampleType))
    {
        outLeftIdx = partnerIdx;
        outRightIdx = sampleIdx;
        return true;
    }
    if (isLinkedChannelType(sA->_sfSampleType) && isLinkedChannelType(sB->_sfSampleType))
    {
        outLeftIdx = std::min(sampleIdx, partnerIdx);
        outRightIdx = std::max(sampleIdx, partnerIdx);
        return true;
    }
    return false;
}

std::vector<StereoZoneEntry> groupInstrumentZones(Soundfont * sf, int sf2Index, int instIndex)
{
    std::vector<StereoZoneEntry> entries;
    if (sf == nullptr || instIndex < 0)
        return entries;

    InstPrst * inst = sf->getInstrument(instIndex);
    if (inst == nullptr || inst->isHidden())
        return entries;

    struct ZoneInfo
    {
        EltID zoneId{elementUnknown};
        int sampleIdx = -1;
        int leftSmplIdx = -1;
        int rightSmplIdx = -1;
        bool isStereoLeft = false;
        bool isStereoRight = false;
        RangesType keyRange{0, 127};
        RangesType velRange{0, 127};
    };

    Division * globalDiv = inst->getGlobalDivision();
    const auto &divs = inst->getDivisions();
    std::vector<ZoneInfo> zones;
    zones.reserve(static_cast<size_t>(divs.positionCount()));

    for (int pos = 0; pos < divs.positionCount(); ++pos)
    {
        Division * div = divs.atPosition(pos);
        if (div == nullptr || div->isHidden())
            continue;
        ZoneInfo info;
        info.zoneId = div->getId();
        info.zoneId.indexSf2 = sf2Index;
        info.keyRange = effectiveRange(div, globalDiv, champ_keyRange);
        info.velRange = effectiveRange(div, globalDiv, champ_velRange);
        if (div->isSet(champ_sampleID))
        {
            info.sampleIdx = static_cast<int>(div->getGen(champ_sampleID).wValue);
            if (resolveMutualStereoSamplePair(sf, info.sampleIdx, info.leftSmplIdx, info.rightSmplIdx))
            {
                info.isStereoLeft = (info.sampleIdx == info.leftSmplIdx);
                info.isStereoRight = (info.sampleIdx == info.rightSmplIdx);
            }
        }
        zones.push_back(info);
    }

    const size_t n = zones.size();
    std::vector<int> partnerIdx(n, -1);

    // Three-pass deterministic matching: exact key+vel match first, partial range match second, positional fallback third.
    for (int pass = 0; pass < 3; ++pass)
    {
        for (size_t i = 0; i < n; ++i)
        {
            if (partnerIdx[i] >= 0 || !zones[i].isStereoLeft)
                continue;
            for (size_t j = 0; j < n; ++j)
            {
                if (i == j || partnerIdx[j] >= 0 || !zones[j].isStereoRight)
                    continue;
                if (zones[j].sampleIdx != zones[i].rightSmplIdx)
                    continue;

                const bool sameKey = rangesEqual(zones[i].keyRange, zones[j].keyRange);
                const bool sameVel = rangesEqual(zones[i].velRange, zones[j].velRange);
                if (pass == 0 && !(sameKey && sameVel))
                    continue;
                if (pass == 1 && !(sameKey || sameVel))
                    continue;

                partnerIdx[i] = static_cast<int>(j);
                partnerIdx[j] = static_cast<int>(i);
                break;
            }
        }
    }

    std::vector<bool> emitted(n, false);
    for (size_t i = 0; i < n; ++i)
    {
        if (emitted[i])
            continue;
        const int p = partnerIdx[i];
        if (p >= 0)
        {
            const size_t leftPos = zones[i].isStereoLeft ? i : static_cast<size_t>(p);
            const size_t rightPos = zones[i].isStereoLeft ? static_cast<size_t>(p) : i;
            emitted[leftPos] = true;
            emitted[rightPos] = true;

            Smpl * sL = sf->getSample(zones[leftPos].leftSmplIdx);
            Smpl * sR = sf->getSample(zones[rightPos].rightSmplIdx);
            std::string baseName;
            if (sL != nullptr && sR != nullptr)
            {
                baseName = SampleUtils::deriveStereoBaseName(sL->display(), sR->display());
                if (baseName.empty())
                    baseName = sL->display();
            }

            StereoZoneEntry entry;
            entry.isStereoPair = true;
            entry.primaryZoneId = zones[leftPos].zoneId;
            entry.partnerZoneId = zones[rightPos].zoneId;
            entry.leftSampleId = EltID(elementSmpl, sf2Index, zones[leftPos].leftSmplIdx);
            entry.rightSampleId = EltID(elementSmpl, sf2Index, zones[rightPos].rightSmplIdx);
            entry.baseName = baseName;
            entries.push_back(std::move(entry));
        }
        else
        {
            emitted[i] = true;
            StereoZoneEntry entry;
            entry.isStereoPair = false;
            entry.primaryZoneId = zones[i].zoneId;
            entries.push_back(std::move(entry));
        }
    }

    return entries;
}

std::vector<StereoZoneEntry> groupInstrumentZones(SoundfontManager * sm, int sf2Index, int instIndex)
{
    if (sm == nullptr || sf2Index < 0 || instIndex < 0)
        return {};
    Soundfont * sf = sm->getSoundfonts()->getSoundfont(sf2Index);
    return groupInstrumentZones(sf, sf2Index, instIndex);
}

bool findStereoPartnerZone(SoundfontManager * sm,
                           const EltID &zoneId,
                           EltID * outPrimaryId,
                           EltID * outPartnerId)
{
    if (sm == nullptr || zoneId.typeElement != elementInstSmpl)
        return false;
    const std::vector<StereoZoneEntry> entries = groupInstrumentZones(sm, zoneId.indexSf2, zoneId.indexElt);
    for (const StereoZoneEntry &e : entries)
    {
        if (!e.isStereoPair)
            continue;
        if (e.primaryZoneId == zoneId || e.partnerZoneId == zoneId)
        {
            if (outPrimaryId != nullptr)
                *outPrimaryId = e.primaryZoneId;
            if (outPartnerId != nullptr)
                *outPartnerId = e.partnerZoneId;
            return true;
        }
    }
    return false;
}

bool setZonePairGenerator(SoundfontManager * sm,
                          const EltID &zoneId,
                          const EltID &partnerZoneId,
                          AttributeType champ,
                          AttributeValue val,
                          bool commitUndo,
                          const std::string &editingSource)
{
    if (sm == nullptr ||
        (zoneId.typeElement != elementInstSmpl && zoneId.typeElement != elementPrstInst) ||
        !hasValidPositiveIndices(zoneId))
        return false;
    EltID primaryCopy = zoneId;
    if (!sm->isValid(primaryCopy))
        return false;

    sm->set(primaryCopy, champ, val);
    EltID partnerCopy = partnerZoneId;
    if ((partnerZoneId.typeElement == elementInstSmpl || partnerZoneId.typeElement == elementPrstInst) &&
        hasValidPositiveIndices(partnerZoneId) &&
        partnerZoneId != zoneId &&
        sm->isValid(partnerCopy))
    {
        sm->set(partnerCopy, champ, val);
    }

    if (commitUndo)
        sm->endEditing(editingSource);
    return true;
}

bool resetZonePairGenerator(SoundfontManager * sm,
                            const EltID &zoneId,
                            const EltID &partnerZoneId,
                            AttributeType champ,
                            bool commitUndo,
                            const std::string &editingSource)
{
    if (sm == nullptr ||
        (zoneId.typeElement != elementInstSmpl && zoneId.typeElement != elementPrstInst) ||
        !hasValidPositiveIndices(zoneId))
        return false;
    EltID primaryCopy = zoneId;
    if (!sm->isValid(primaryCopy))
        return false;

    sm->reset(primaryCopy, champ);
    EltID partnerCopy = partnerZoneId;
    if ((partnerZoneId.typeElement == elementInstSmpl || partnerZoneId.typeElement == elementPrstInst) &&
        hasValidPositiveIndices(partnerZoneId) &&
        partnerZoneId != zoneId &&
        sm->isValid(partnerCopy))
    {
        sm->reset(partnerCopy, champ);
    }

    if (commitUndo)
        sm->endEditing(editingSource);
    return true;
}

} // namespace SoundfontBinder
