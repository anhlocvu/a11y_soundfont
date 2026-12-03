/***************************************************************************
**  a11y_soundfont - Pure C++17 SoundFont maintenance and report tools    **
**  Adapted from Polyphone (GPL-3.0)                                      **
***************************************************************************/

#include "maintenancetools.h"
#include "soundfontmanager.h"
#include <algorithm>
#include <iomanip>
#include <sstream>

namespace Tools
{

namespace {

void clearMods(SoundfontManager *sm, EltID id)
{
    for (int modIdx : sm->getSiblings(id))
    {
        id.indexMod = modIdx;
        sm->remove(id);
    }
}

void clearModsInst(SoundfontManager *sm, EltID idInst)
{
    clearMods(sm, EltID(elementInstMod, idInst.indexSf2, idInst.indexElt));
    EltID idDiv(elementInstSmpl, idInst.indexSf2, idInst.indexElt);
    for (int divIdx : sm->getSiblings(idDiv))
        clearMods(sm, EltID(elementInstSmplMod, idInst.indexSf2, idInst.indexElt, divIdx));
}

void clearModsPrst(SoundfontManager *sm, EltID idPrst)
{
    clearMods(sm, EltID(elementPrstMod, idPrst.indexSf2, idPrst.indexElt));
    EltID idDiv(elementPrstInst, idPrst.indexSf2, idPrst.indexElt);
    for (int divIdx : sm->getSiblings(idDiv))
        clearMods(sm, EltID(elementPrstInstMod, idPrst.indexSf2, idPrst.indexElt, divIdx));
}

} // namespace

// ---- ToolCleanUnused ----

ToolResult ToolCleanUnused::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &)
{
    if (!isCompatible(ids))
        return {false, false, "Select a SoundFont first."};

    int removedInst = 0;
    int removedSmpl = 0;

    for (const EltID &sf2Id : ids)
    {
        std::vector<int> insts = sm->getSiblings(EltID(elementInst, sf2Id.indexSf2));
        std::vector<int> prsts = sm->getSiblings(EltID(elementPrst, sf2Id.indexSf2));

        for (int instIdx : insts)
        {
            bool used = false;
            for (int prstIdx : prsts)
            {
                EltID divParent(elementPrstInst, sf2Id.indexSf2, prstIdx);
                for (int divIdx : sm->getSiblings(divParent))
                {
                    EltID divId(elementPrstInst, sf2Id.indexSf2, prstIdx, divIdx);
                    if (sm->get(divId, champ_instrument).wValue == instIdx)
                    {
                        used = true;
                        break;
                    }
                }
                if (used)
                    break;
            }
            if (!used)
            {
                sm->remove(EltID(elementInst, sf2Id.indexSf2, instIdx));
                ++removedInst;
            }
        }

        // Re-read remaining instruments before checking sample usage
        std::vector<int> remainingInsts = sm->getSiblings(EltID(elementInst, sf2Id.indexSf2));
        std::vector<int> smpls = sm->getSiblings(EltID(elementSmpl, sf2Id.indexSf2));
        for (int smplIdx : smpls)
        {
            bool used = false;
            for (int instIdx : remainingInsts)
            {
                EltID divParent(elementInstSmpl, sf2Id.indexSf2, instIdx);
                for (int divIdx : sm->getSiblings(divParent))
                {
                    EltID divId(elementInstSmpl, sf2Id.indexSf2, instIdx, divIdx);
                    if (sm->get(divId, champ_sampleID).wValue == smplIdx)
                    {
                        used = true;
                        break;
                    }
                }
                if (used)
                    break;
            }
            if (!used)
            {
                sm->remove(EltID(elementSmpl, sf2Id.indexSf2, smplIdx));
                ++removedSmpl;
            }
        }
    }

    std::string msg = "Removed " + std::to_string(removedInst) + " unused instrument(s) and " +
                      std::to_string(removedSmpl) + " unused sample(s).";
    return {true, (removedInst + removedSmpl) > 0, msg};
}

// ---- ToolRemoveModulators ----

ToolResult ToolRemoveModulators::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &)
{
    if (!isCompatible(ids))
        return {false, false, "Select a SoundFont, instrument, or preset first."};

    for (const EltID &id : ids)
    {
        if (id.typeElement == elementSf2)
        {
            for (int i : sm->getSiblings(EltID(elementInst, id.indexSf2)))
                clearModsInst(sm, EltID(elementInst, id.indexSf2, i));
            for (int i : sm->getSiblings(EltID(elementPrst, id.indexSf2)))
                clearModsPrst(sm, EltID(elementPrst, id.indexSf2, i));
        }
        else if (id.typeElement == elementInst || id.typeElement == elementInstSmpl)
        {
            clearModsInst(sm, EltID(elementInst, id.indexSf2, id.indexElt));
        }
        else if (id.typeElement == elementPrst || id.typeElement == elementPrstInst)
        {
            clearModsPrst(sm, EltID(elementPrst, id.indexSf2, id.indexElt));
        }
    }

    return {true, true, "Removed custom modulators from selected element(s)."};
}

// ---- ToolPresetList ----

std::vector<ToolParamDef> ToolPresetList::parameters() const
{
    return {
        {"format", "Output format", "Format of the preset listing.", ToolParamType::Choice, 0, 0, 1, 1, 0, false,
         {"Plain text lines", "CSV (Bank,Preset,Name)"}}
    };
}

ToolResult ToolPresetList::run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params)
{
    if (!isCompatible(ids) || ids.empty())
        return {false, false, "Select a SoundFont first."};

    bool csv = (params.getChoice("format", 0) == 1);
    struct PresetRow { uint16_t bank; uint16_t preset; std::string name; };
    std::vector<PresetRow> rows;

    EltID idPrst(elementPrst, ids[0].indexSf2);
    for (int idx : sm->getSiblings(idPrst))
    {
        idPrst.indexElt = idx;
        rows.push_back({
            sm->get(idPrst, champ_wBank).wValue,
            sm->get(idPrst, champ_wPreset).wValue,
            sm->getQstr(idPrst, champ_name)
        });
    }

    std::sort(rows.begin(), rows.end(), [](const PresetRow &a, const PresetRow &b) {
        if (a.bank != b.bank) return a.bank < b.bank;
        return a.preset < b.preset;
    });

    std::ostringstream oss;
    if (csv)
        oss << "Bank,Preset,Name\n";
    for (const auto &r : rows)
    {
        if (csv)
            oss << r.bank << "," << r.preset << "," << r.name << "\n";
        else
            oss << std::setw(3) << std::setfill('0') << r.bank << ":"
                << std::setw(3) << std::setfill('0') << r.preset << " " << r.name << "\n";
    }
    if (rows.empty())
        oss << "No presets found.";

    return {true, false, oss.str()};
}

void registerMaintenanceTools(std::vector<std::unique_ptr<ITool>> &out)
{
    out.push_back(std::make_unique<ToolCleanUnused>());
    out.push_back(std::make_unique<ToolRemoveModulators>());
    out.push_back(std::make_unique<ToolPresetList>());
}

} // namespace Tools
