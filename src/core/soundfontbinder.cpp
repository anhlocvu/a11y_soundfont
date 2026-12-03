/***************************************************************************
**  a11y_soundfont - Pure C++17 Batch Binding & Delete Helpers            **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#include "soundfontbinder.h"
#include "soundfontmanager.h"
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

} // namespace SoundfontBinder
