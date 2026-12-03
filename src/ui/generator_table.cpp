/***************************************************************************
**  a11y_soundfont - Accessible Generator & Modulator Table Panel         **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#include "generator_table.h"
#include "a11y_helpers.h"
#include "attribute.h"
#include "keynamemanager.h"
#include "sampleutils.h"
#include "soundfontbinder.h"
#include "soundfontmanager.h"
#include "utils.h"
#include <wx/spinctrl.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace
{
const std::vector<AttributeType> kInstGenerators = {
    champ_keyRange, champ_velRange, champ_initialAttenuation, champ_pan,
    champ_coarseTune, champ_fineTune, champ_overridingRootKey, champ_scaleTuning,
    champ_sampleModes, champ_exclusiveClass,
    champ_delayVolEnv, champ_attackVolEnv, champ_holdVolEnv, champ_decayVolEnv,
    champ_sustainVolEnv, champ_releaseVolEnv, champ_keynumToVolEnvHold, champ_keynumToVolEnvDecay,
    champ_initialFilterFc, champ_initialFilterQ,
    champ_delayModEnv, champ_attackModEnv, champ_holdModEnv, champ_decayModEnv,
    champ_sustainModEnv, champ_releaseModEnv, champ_modEnvToPitch, champ_modEnvToFilterFc,
    champ_delayModLFO, champ_freqModLFO, champ_modLfoToPitch, champ_modLfoToFilterFc, champ_modLfoToVolume,
    champ_delayVibLFO, champ_freqVibLFO, champ_vibLfoToPitch,
    champ_chorusEffectsSend, champ_reverbEffectsSend,
    champ_startAddrsOffset, champ_endAddrsOffset, champ_startloopAddrsOffset, champ_endloopAddrsOffset
};

const std::vector<AttributeType> kPrstGenerators = {
    champ_keyRange, champ_velRange, champ_initialAttenuation, champ_pan,
    champ_coarseTune, champ_fineTune, champ_scaleTuning,
    champ_delayVolEnv, champ_attackVolEnv, champ_holdVolEnv, champ_decayVolEnv,
    champ_sustainVolEnv, champ_releaseVolEnv,
    champ_initialFilterFc, champ_initialFilterQ,
    champ_delayModEnv, champ_attackModEnv, champ_holdModEnv, champ_decayModEnv,
    champ_sustainModEnv, champ_releaseModEnv, champ_modEnvToPitch, champ_modEnvToFilterFc,
    champ_delayModLFO, champ_freqModLFO, champ_modLfoToPitch, champ_modLfoToFilterFc, champ_modLfoToVolume,
    champ_delayVibLFO, champ_freqVibLFO, champ_vibLfoToPitch,
    champ_chorusEffectsSend, champ_reverbEffectsSend
};

bool zoneAttributeValuesEqual(AttributeType champ, bool setA, AttributeValue a, bool setB, AttributeValue b)
{
    if (setA != setB)
        return false;
    if (!setA)
        return true;
    if (champ == champ_keyRange || champ == champ_velRange)
        return a.rValue.byLo == b.rValue.byLo && a.rValue.byHi == b.rValue.byHi;
    return a.wValue == b.wValue;
}

ModulatorData readModulatorData(SoundfontManager * sm, const EltID &modId)
{
    ModulatorData mod;
    mod.srcOper = sm->get(modId, champ_sfModSrcOper).sfModValue;
    mod.amtSrcOper = sm->get(modId, champ_sfModAmtSrcOper).sfModValue;
    mod.destOper = sm->get(modId, champ_sfModDestOper).wValue;
    mod.amount = sm->get(modId, champ_modAmount).shValue;
    return mod;
}

int findMatchingPartnerModulator(SoundfontManager * sm,
                                 const EltID &partnerZoneId,
                                 const ModulatorData &refMod)
{
    if (sm == nullptr)
        return -1;
    EltID query = partnerZoneId;
    query.typeElement = elementInstSmplMod;
    const std::vector<int> siblings = sm->getSiblings(query);
    int fallbackMatch = -1;
    for (int idx : siblings)
    {
        EltID modId = query;
        modId.indexMod = idx;
        if (!sm->isValid(modId))
            continue;
        const ModulatorData candidate = readModulatorData(sm, modId);
        if (candidate.srcOper == refMod.srcOper &&
            candidate.amtSrcOper == refMod.amtSrcOper &&
            candidate.destOper == refMod.destOper)
        {
            if (candidate.amount == refMod.amount)
                return idx;
            if (fallbackMatch < 0)
                fallbackMatch = idx;
        }
    }
    return fallbackMatch;
}
} // namespace

GeneratorTablePanel::GeneratorTablePanel(wxWindow * parent,
                                         SoundfontManager * sm,
                                         std::function<void(const wxString &)> onAnnounce,
                                         std::function<void(const EltID &)> onElementEdited) :
    wxPanel(parent, wxID_ANY),
    _sm(sm),
    _onAnnounce(std::move(onAnnounce)),
    _onElementEdited(std::move(onElementEdited)),
    _elementId(elementUnknown),
    _globalId(elementUnknown),
    _zoneId(elementUnknown),
    _partnerZoneId(elementUnknown)
{
    SetName("Generator and Modulator Editor Pane");
    A11y::applySystemTheme(this);

    auto * root = new wxBoxSizer(wxVERTICAL);
    _lblHeader = new wxStaticText(this, wxID_ANY, "Select an Instrument, Preset, or Zone in the tree.");
    root->Add(_lblHeader, 0, wxALL | wxEXPAND, 8);

    _tabs = new wxNotebook(this, wxID_ANY);
    A11y::setAccessibleName(_tabs, "Mapping Parameter Views");

    // --- Tab 1: Generators ---
    auto * genPage = new wxPanel(_tabs, wxID_ANY);
    A11y::applySystemTheme(genPage);
    auto * genSizer = new wxBoxSizer(wxVERTICAL);

    _genList = new wxListCtrl(genPage, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                              wxLC_REPORT | wxLC_SINGLE_SEL | wxLC_HRULES | wxLC_VRULES);
    A11y::setAccessibleName(_genList, "SF2 Generators Table");
    _genList->AppendColumn("Parameter", wxLIST_FORMAT_LEFT, 210);
    _genList->AppendColumn("Global Value", wxLIST_FORMAT_LEFT, 140);
    _genList->AppendColumn("Zone Value", wxLIST_FORMAT_LEFT, 140);
    _genList->AppendColumn("Notes", wxLIST_FORMAT_LEFT, 160);
    genSizer->Add(_genList, 1, wxALL | wxEXPAND, 6);

    auto * genBtnRow = new wxBoxSizer(wxHORIZONTAL);
    auto * btnEditGen = new wxButton(genPage, wxID_ANY, "Edi&t Parameter (Enter / F2)");
    auto * btnResetGen = new wxButton(genPage, wxID_ANY, "Rese&t Parameter (Del)");
    genBtnRow->Add(btnEditGen, 0, wxRIGHT, 8);
    genBtnRow->Add(btnResetGen, 0);
    genSizer->Add(genBtnRow, 0, wxLEFT | wxRIGHT | wxBOTTOM, 6);
    genPage->SetSizer(genSizer);
    _tabs->AddPage(genPage, "Generators");

    // --- Tab 2: Modulators ---
    auto * modPage = new wxPanel(_tabs, wxID_ANY);
    A11y::applySystemTheme(modPage);
    auto * modSizer = new wxBoxSizer(wxVERTICAL);

    _modList = new wxListCtrl(modPage, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                              wxLC_REPORT | wxLC_SINGLE_SEL | wxLC_HRULES | wxLC_VRULES);
    A11y::setAccessibleName(_modList, "Modulators List");
    _modList->AppendColumn("Index", wxLIST_FORMAT_LEFT, 60);
    _modList->AppendColumn("Source", wxLIST_FORMAT_LEFT, 160);
    _modList->AppendColumn("Amount Source", wxLIST_FORMAT_LEFT, 140);
    _modList->AppendColumn("Destination", wxLIST_FORMAT_LEFT, 180);
    _modList->AppendColumn("Amount", wxLIST_FORMAT_LEFT, 80);
    modSizer->Add(_modList, 1, wxALL | wxEXPAND, 6);

    auto * modBtnRow = new wxBoxSizer(wxHORIZONTAL);
    auto * btnAddMod = new wxButton(modPage, wxID_ANY, "Add &Modulator");
    auto * btnEditMod = new wxButton(modPage, wxID_ANY, "Edit Mod&ulator");
    auto * btnDelMod = new wxButton(modPage, wxID_ANY, "Remove Mo&dulator");
    modBtnRow->Add(btnAddMod, 0, wxRIGHT, 6);
    modBtnRow->Add(btnEditMod, 0, wxRIGHT, 6);
    modBtnRow->Add(btnDelMod, 0);
    modSizer->Add(modBtnRow, 0, wxLEFT | wxRIGHT | wxBOTTOM, 6);
    modPage->SetSizer(modSizer);
    _tabs->AddPage(modPage, "Modulators");

    root->Add(_tabs, 1, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, 6);
    SetSizer(root);

    _genList->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent &ev) {
        editGeneratorAtRow(ev.GetIndex());
    });
    _genList->Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent &ev) {
        const long sel = _genList->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
        if (ev.GetKeyCode() == WXK_F2 && sel >= 0)
            editGeneratorAtRow(sel);
        else if ((ev.GetKeyCode() == WXK_DELETE || ev.GetKeyCode() == WXK_BACK) && sel >= 0)
            resetGeneratorAtRow(sel);
        else
            ev.Skip();
    });
    btnEditGen->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
        const long sel = _genList->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
        if (sel >= 0)
            editGeneratorAtRow(sel);
        else if (_onAnnounce)
            _onAnnounce("Select a generator row first.");
    });
    btnResetGen->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
        const long sel = _genList->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
        if (sel >= 0)
            resetGeneratorAtRow(sel);
        else if (_onAnnounce)
            _onAnnounce("Select a generator row first.");
    });

    btnAddMod->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { addModulator(); });
    btnEditMod->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
        const long sel = _modList->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
        if (sel >= 0)
            editModulatorAtRow(sel);
        else if (_onAnnounce)
            _onAnnounce("Select a modulator row first.");
    });
    btnDelMod->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
        const long sel = _modList->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
        if (sel >= 0)
            deleteModulatorAtRow(sel);
        else if (_onAnnounce)
            _onAnnounce("Select a modulator row first.");
    });
    _modList->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent &ev) {
        editModulatorAtRow(ev.GetIndex());
    });
    _modList->Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent &ev) {
        const long sel = _modList->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
        if (ev.GetKeyCode() == WXK_F2 && sel >= 0)
            editModulatorAtRow(sel);
        else if ((ev.GetKeyCode() == WXK_DELETE || ev.GetKeyCode() == WXK_BACK) && sel >= 0)
            deleteModulatorAtRow(sel);
        else
            ev.Skip();
    });
}

void GeneratorTablePanel::focusPrimaryControl()
{
    if (_tabs->GetSelection() == 0 && _genList != nullptr)
        _genList->SetFocus();
    else if (_modList != nullptr)
        _modList->SetFocus();
}

void GeneratorTablePanel::loadElement(const EltID &id, const EltID &partnerId)
{
    _elementId = id;
    _isPrst = id.isPrst();
    _hasZone = (id.typeElement == elementInstSmpl || id.typeElement == elementPrstInst);
    _globalId = EltID(_isPrst ? elementPrst : elementInst, id.indexSf2, id.indexElt);
    _zoneId = _hasZone ? id : EltID(elementUnknown);

    const bool validBaseIndices = (id.indexSf2 >= 0 && id.indexElt >= 0 && (!_hasZone || id.indexElt2 >= 0));
    EltID partnerCopy = partnerId;
    _hasPartnerZone = (validBaseIndices && _hasZone && !_isPrst && _sm != nullptr &&
                       partnerId.typeElement == elementInstSmpl &&
                       partnerId.indexSf2 >= 0 && partnerId.indexElt >= 0 && partnerId.indexElt2 >= 0 &&
                       partnerId != id && _sm->isValid(partnerCopy));
    _partnerZoneId = _hasPartnerZone ? partnerId : EltID(elementUnknown);

    if (validBaseIndices && _sm != nullptr && _sm->isValid(_globalId))
    {
        const std::string parentName = _sm->getQstr(_globalId, champ_name);
        if (_hasZone && _hasPartnerZone)
        {
            std::string baseName;
            if (_sm->isSet(_zoneId, champ_sampleID) && _sm->isSet(_partnerZoneId, champ_sampleID))
            {
                const EltID smplL(elementSmpl, _zoneId.indexSf2, _sm->get(_zoneId, champ_sampleID).wValue);
                const EltID smplR(elementSmpl, _partnerZoneId.indexSf2, _sm->get(_partnerZoneId, champ_sampleID).wValue);
                EltID cL = smplL, cR = smplR;
                if (_sm->isValid(cL) && _sm->isValid(cR))
                    baseName = SampleUtils::deriveStereoBaseName(_sm->getQstr(smplL, champ_name),
                                                                 _sm->getQstr(smplR, champ_name));
            }
            if (baseName.empty())
                baseName = "Stereo Pair";
            _lblHeader->SetLabel(wxString::Format("Editing Instrument: %s (Stereo Zone: %s, Zones #%d & #%d)",
                                                  A11y::toWx(parentName),
                                                  A11y::toWx(baseName),
                                                  _zoneId.indexElt2,
                                                  _partnerZoneId.indexElt2));
        }
        else if (_hasZone)
        {
            _lblHeader->SetLabel(wxString::Format("Editing %s: %s (Selected Zone #%d)",
                                                  _isPrst ? "Preset" : "Instrument",
                                                  A11y::toWx(parentName),
                                                  id.indexElt2));
        }
        else
        {
            _lblHeader->SetLabel(wxString::Format("Editing Global %s: %s",
                                                  _isPrst ? "Preset" : "Instrument",
                                                  A11y::toWx(parentName)));
        }
    }
    populateGenerators();
    populateModulators();
}

std::string GeneratorTablePanel::formatGeneratorValue(AttributeType champ, bool isSet, AttributeValue val, bool isPrst) const
{
    if (!isSet)
        return "(unset)";
    if (champ == champ_keyRange)
    {
        auto * knm = KeyNameManager::getInstance();
        return knm->getKeyName(val.rValue.byLo) + "-" + knm->getKeyName(val.rValue.byHi) +
               " (" + std::to_string(val.rValue.byLo) + "-" + std::to_string(val.rValue.byHi) + ")";
    }
    if (champ == champ_velRange)
        return std::to_string(val.rValue.byLo) + "-" + std::to_string(val.rValue.byHi);
    if (champ == champ_overridingRootKey)
    {
        return KeyNameManager::getInstance()->getKeyName(val.wValue) +
               " (" + std::to_string(val.wValue) + ")";
    }
    if (champ == champ_sampleModes)
    {
        switch (val.wValue)
        {
        case 0: return "0 (No Loop)";
        case 1: return "1 (Continuous Loop)";
        case 3: return "3 (Loop & Continue)";
        default: return std::to_string(val.wValue);
        }
    }

    const double realVal = Attribute(champ, isPrst, val).getRealValue();
    return wxString::Format("%.3f", realVal).ToStdString();
}

bool GeneratorTablePanel::parseGeneratorInput(AttributeType champ, bool isPrst, const std::string &text, AttributeValue &outVal) const
{
    std::string trimmed = Utils::trim(text);
    if (trimmed.empty())
        return false;

    if (champ == champ_keyRange || champ == champ_velRange)
    {
        const size_t dash = trimmed.find('-');
        std::string loStr = (dash == std::string::npos) ? trimmed : Utils::trim(trimmed.substr(0, dash));
        std::string hiStr = (dash == std::string::npos) ? trimmed : Utils::trim(trimmed.substr(dash + 1));

        int lo = -1;
        int hi = -1;
        if (champ == champ_keyRange)
        {
            lo = KeyNameManager::getInstance()->getKeyNum(loStr);
            hi = KeyNameManager::getInstance()->getKeyNum(hiStr);
        }
        else
        {
            lo = std::atoi(loStr.c_str());
            hi = std::atoi(hiStr.c_str());
        }
        if (lo < 0 || lo > 127 || hi < 0 || hi > 127)
            return false;
        outVal.rValue.byLo = static_cast<uint8_t>(std::min(lo, hi));
        outVal.rValue.byHi = static_cast<uint8_t>(std::max(lo, hi));
        return true;
    }

    if (champ == champ_overridingRootKey)
    {
        const int key = KeyNameManager::getInstance()->getKeyNum(trimmed);
        if (key < 0 || key > 127)
            return false;
        outVal.wValue = static_cast<uint16_t>(key);
        return true;
    }

    char * end = nullptr;
    const double num = std::strtod(trimmed.c_str(), &end);
    if (end == trimmed.c_str())
        return false;

    Attribute attr(champ, isPrst, num);
    outVal = attr.getStoredValue();
    return true;
}

void GeneratorTablePanel::populateGenerators()
{
    if (_genList == nullptr || _sm == nullptr)
        return;

    const long prevSel = _genList->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
    _genList->Freeze();
    _genList->DeleteAllItems();
    _genFields = _isPrst ? kPrstGenerators : kInstGenerators;

    for (size_t i = 0; i < _genFields.size(); ++i)
    {
        const AttributeType champ = _genFields[i];
        const std::string desc = Attribute::getDescription(champ, _isPrst);
        const bool gSet = _sm->isValid(_globalId) && _sm->isSet(_globalId, champ);
        const AttributeValue gVal = gSet ? _sm->get(_globalId, champ) : AttributeValue{};
        const bool zSet = _hasZone && _sm->isValid(_zoneId) && _sm->isSet(_zoneId, champ);
        const AttributeValue zVal = zSet ? _sm->get(_zoneId, champ) : AttributeValue{};

        wxString zoneColText = "-";
        if (_hasZone)
        {
            if (_hasPartnerZone && _sm->isValid(_partnerZoneId))
            {
                const bool pSet = _sm->isSet(_partnerZoneId, champ);
                const AttributeValue pVal = pSet ? _sm->get(_partnerZoneId, champ) : AttributeValue{};
                if (zoneAttributeValuesEqual(champ, zSet, zVal, pSet, pVal))
                {
                    zoneColText = A11y::toWx(formatGeneratorValue(champ, zSet, zVal, _isPrst));
                }
                else
                {
                    zoneColText = A11y::toWx("Mixed (L: " + formatGeneratorValue(champ, zSet, zVal, _isPrst) +
                                             ", R: " + formatGeneratorValue(champ, pSet, pVal, _isPrst) + ")");
                }
            }
            else
            {
                zoneColText = A11y::toWx(formatGeneratorValue(champ, zSet, zVal, _isPrst));
            }
        }

        const long row = _genList->InsertItem(static_cast<long>(i), A11y::toWx(desc));
        _genList->SetItem(row, 1, A11y::toWx(formatGeneratorValue(champ, gSet, gVal, _isPrst)));
        _genList->SetItem(row, 2, zoneColText);
        wxString hint = (champ == champ_keyRange) ? "e.g. C2-C5 or 36-72"
                      : (champ == champ_velRange) ? "e.g. 0-127"
                      : (champ == champ_sampleModes) ? "0=None, 1=Loop, 3=Sustain"
                      : "Enter numeric value";
        _genList->SetItem(row, 3, hint);
    }

    _genList->Thaw();
    if (_genList->GetItemCount() > 0)
    {
        const long targetRow = (prevSel >= 0 && prevSel < _genList->GetItemCount()) ? prevSel : 0;
        _genList->SetItemState(targetRow, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED,
                               wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED);
    }
}

void GeneratorTablePanel::finishGeneratorChange(bool pairedMode, const EltID &targetId)
{
    populateGenerators();
    if (_onElementEdited)
    {
        _onElementEdited(targetId);
        if (pairedMode)
            _onElementEdited(_partnerZoneId);
    }
}

void GeneratorTablePanel::editGeneratorAtRow(long row)
{
    if (_sm == nullptr || row < 0 || row >= static_cast<long>(_genFields.size()))
        return;

    const AttributeType champ = _genFields[static_cast<size_t>(row)];
    EltID targetId = _hasZone ? _zoneId : _globalId;
    if (targetId.indexSf2 < 0 || targetId.indexElt < 0 || (_hasZone && targetId.indexElt2 < 0) || !_sm->isValid(targetId))
        return;

    const bool pairedMode = (_hasZone && _hasPartnerZone &&
                             _partnerZoneId.indexSf2 >= 0 && _partnerZoneId.indexElt >= 0 && _partnerZoneId.indexElt2 >= 0 &&
                             _sm->isValid(_partnerZoneId));
    const std::string paramName = Attribute::getDescription(champ, _isPrst);
    const bool isSet = _sm->isSet(targetId, champ);
    const AttributeValue cur = isSet ? _sm->get(targetId, champ) : AttributeValue{};
    bool useInitialValue = isSet;
    bool isMixed = false;
    bool pSet = false;
    AttributeValue pCur{};
    if (pairedMode)
    {
        pSet = _sm->isSet(_partnerZoneId, champ);
        pCur = pSet ? _sm->get(_partnerZoneId, champ) : AttributeValue{};
        const bool equal = zoneAttributeValuesEqual(champ, isSet, cur, pSet, pCur);
        useInitialValue = isSet && equal;
        isMixed = !equal;
    }

    std::string initialStr;
    if (useInitialValue)
    {
        if (champ == champ_keyRange || champ == champ_velRange)
            initialStr = std::to_string(cur.rValue.byLo) + "-" + std::to_string(cur.rValue.byHi);
        else if (champ == champ_overridingRootKey)
            initialStr = KeyNameManager::getInstance()->getKeyName(cur.wValue);
        else
            initialStr = wxString::Format("%.3f", Attribute(champ, _isPrst, cur).getRealValue()).ToStdString();
    }

    wxDialog dlg(this, wxID_ANY, wxString::Format("Edit Generator: %s", A11y::toWx(paramName)),
                 wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE);
    A11y::applySystemTheme(&dlg);
    A11y::installSysColourHandler(&dlg);
    auto * sizer = new wxBoxSizer(wxVERTICAL);

    const wxString targetStr = _hasZone
        ? (pairedMode ? wxString("Stereo Zone (L + R)") : wxString("Selected Zone"))
        : wxString("Global Zone");
    wxString targetMsg = wxString::Format("Target: %s", targetStr);
    if (isMixed)
    {
        targetMsg += A11y::toWx("\nCurrent values: L = " + formatGeneratorValue(champ, isSet, cur, _isPrst) +
                                ", R = " + formatGeneratorValue(champ, pSet, pCur, _isPrst));
        targetMsg += "\nEntering a value applies to both L and R zones (leave blank to keep Mixed, or press Del in table to reset).";
    }
    else
    {
        targetMsg += "\nLeave blank to reset to unset (or press Del in table).";
    }
    if (pairedMode && champ == champ_pan)
        targetMsg += "\nNote: Setting Pan applies the same value to both L and R zones.";
    auto * targetLbl = new wxStaticText(&dlg, wxID_ANY, targetMsg);
    sizer->Add(targetLbl, 0, wxALL, 10);

    auto * grid = new wxFlexGridSizer(2, 8, 8);
    grid->AddGrowableCol(1, 1);
    auto * txtValue = A11y::addTextField(&dlg, grid,
                                         wxString::Format("&Value (%s):", targetStr),
                                         A11y::toWx(initialStr), 0, wxSize(240, -1));
    sizer->Add(grid, 0, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, 10);

    sizer->Add(dlg.CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxALL | wxEXPAND, 10);
    dlg.SetSizerAndFit(sizer);
    dlg.CentreOnParent();
    dlg.Bind(wxEVT_INIT_DIALOG, [txtValue](wxInitDialogEvent &) {
        txtValue->SetFocus();
        txtValue->SelectAll();
    });

    wxString statusMsg;
    while (dlg.ShowModal() == wxID_OK)
    {
        AttributeValue parsed{};
        const std::string input = A11y::toUtf8(txtValue->GetValue());
        if (input.empty())
        {
            if (isMixed)
            {
                statusMsg = wxString::Format("%s Mixed values kept unchanged (press Del to reset both zones).",
                                             A11y::toWx(paramName));
                break;
            }
            if (pairedMode)
                SoundfontBinder::resetZonePairGenerator(_sm, _zoneId, _partnerZoneId, champ, true, "generator_table:reset");
            else
            {
                _sm->reset(targetId, champ);
                _sm->endEditing("generator_table:reset");
            }
            finishGeneratorChange(pairedMode, targetId);
            statusMsg = pairedMode
                ? wxString::Format("%s reset to unset for both L and R zones.", A11y::toWx(paramName))
                : wxString::Format("%s reset to unset.", A11y::toWx(paramName));
            break;
        }
        if (parseGeneratorInput(champ, _isPrst, input, parsed))
        {
            if (pairedMode)
                SoundfontBinder::setZonePairGenerator(_sm, _zoneId, _partnerZoneId, champ, parsed, true, "generator_table:edit");
            else
            {
                _sm->set(targetId, champ, parsed);
                _sm->endEditing("generator_table:edit");
            }
            finishGeneratorChange(pairedMode, targetId);
            statusMsg = pairedMode
                ? wxString::Format("%s set to %s for both L and R zones.",
                                   A11y::toWx(paramName),
                                   A11y::toWx(formatGeneratorValue(champ, true, parsed, _isPrst)))
                : wxString::Format("%s set to %s.",
                                   A11y::toWx(paramName),
                                   A11y::toWx(formatGeneratorValue(champ, true, parsed, _isPrst)));
            break;
        }
        wxMessageBox(wxString::Format("Invalid format for %s.", A11y::toWx(paramName)),
                     "Invalid Generator Value", wxOK | wxICON_WARNING, &dlg);
        txtValue->SetFocus();
        txtValue->SelectAll();
    }

    A11y::restoreListFocus(_genList, row);
    if (_onAnnounce && !statusMsg.IsEmpty())
        _onAnnounce(statusMsg);
}

void GeneratorTablePanel::resetGeneratorAtRow(long row)
{
    if (_sm == nullptr || row < 0 || row >= static_cast<long>(_genFields.size()))
        return;

    const AttributeType champ = _genFields[static_cast<size_t>(row)];
    EltID targetId = _hasZone ? _zoneId : _globalId;
    if (targetId.indexSf2 < 0 || targetId.indexElt < 0 || (_hasZone && targetId.indexElt2 < 0) || !_sm->isValid(targetId))
        return;

    const bool pairedMode = (_hasZone && _hasPartnerZone &&
                             _partnerZoneId.indexSf2 >= 0 && _partnerZoneId.indexElt >= 0 && _partnerZoneId.indexElt2 >= 0 &&
                             _sm->isValid(_partnerZoneId));
    if (pairedMode)
        SoundfontBinder::resetZonePairGenerator(_sm, _zoneId, _partnerZoneId, champ, true, "generator_table:reset");
    else
    {
        _sm->reset(targetId, champ);
        _sm->endEditing("generator_table:reset");
    }
    finishGeneratorChange(pairedMode, targetId);
    A11y::restoreListFocus(_genList, row);
    if (_onAnnounce)
    {
        _onAnnounce(pairedMode
            ? wxString::Format("%s reset for both L and R zones.", A11y::toWx(Attribute::getDescription(champ, _isPrst)))
            : wxString::Format("%s reset.", A11y::toWx(Attribute::getDescription(champ, _isPrst))));
    }
}

std::string GeneratorTablePanel::describeModulatorSource(SFModulator mod)
{
    if (mod.CC)
        return "CC " + std::to_string(mod.Index);
    switch (mod.Index)
    {
    case 0: return "None";
    case 2: return "Note-On Velocity";
    case 3: return "Note-On Key Number";
    case 10: return "Poly Pressure";
    case 13: return "Channel Pressure";
    case 14: return "Pitch Wheel";
    case 16: return "Pitch Wheel Sens";
    default: return "Controller #" + std::to_string(mod.Index);
    }
}

std::string GeneratorTablePanel::describeModulatorRow(const ModulatorData &mod, bool isPrst) const
{
    return Attribute::getDescription(static_cast<AttributeType>(mod.destOper), isPrst);
}

void GeneratorTablePanel::populateModulators()
{
    if (_modList == nullptr || _sm == nullptr)
        return;

    const long prevSel = _modList->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
    _modList->Freeze();
    _modList->DeleteAllItems();
    _modRows.clear();

    const ElementType modType = _hasZone
        ? (_isPrst ? elementPrstInstMod : elementInstSmplMod)
        : (_isPrst ? elementPrstMod : elementInstMod);
    EltID parentForMod = _hasZone ? _zoneId : _globalId;
    if (parentForMod.indexSf2 < 0 || parentForMod.indexElt < 0 || (_hasZone && parentForMod.indexElt2 < 0))
    {
        _modList->Thaw();
        return;
    }
    parentForMod.typeElement = modType;

    const bool pairedMode = (_hasZone && _hasPartnerZone && _sm->isValid(_partnerZoneId));
    std::vector<int> matchedPartnerMods;

    const std::vector<int> siblings = _sm->getSiblings(parentForMod);
    for (int modIdx : siblings)
    {
        EltID modId = parentForMod;
        modId.indexMod = modIdx;
        if (!_sm->isValid(modId))
            continue;
        ModulatorData mod = readModulatorData(_sm, modId);

        std::string destText = describeModulatorRow(mod, _isPrst);
        std::string amtText = std::to_string(mod.amount);
        int partnerModIdx = -1;
        if (pairedMode)
        {
            partnerModIdx = findMatchingPartnerModulator(_sm, _partnerZoneId, mod);
            if (partnerModIdx >= 0)
            {
                matchedPartnerMods.push_back(partnerModIdx);
                EltID pModId = _partnerZoneId;
                pModId.typeElement = elementInstSmplMod;
                pModId.indexMod = partnerModIdx;
                const int16_t pAmt = _sm->get(pModId, champ_modAmount).shValue;
                if (pAmt == mod.amount)
                {
                    destText += " [L+R]";
                }
                else
                {
                    destText += " [L+R Mixed]";
                    amtText = "L: " + std::to_string(mod.amount) + ", R: " + std::to_string(pAmt);
                }
            }
            else
            {
                destText += " [L only]";
            }
        }

        const long r = _modList->InsertItem(_modList->GetItemCount(), wxString::Format("%d", modIdx));
        _modList->SetItem(r, 1, A11y::toWx(describeModulatorSource(mod.srcOper)));
        _modList->SetItem(r, 2, A11y::toWx(describeModulatorSource(mod.amtSrcOper)));
        _modList->SetItem(r, 3, A11y::toWx(destText));
        _modList->SetItem(r, 4, A11y::toWx(amtText));
        _modRows.push_back({parentForMod, modIdx, partnerModIdx, false});
    }

    if (pairedMode)
    {
        EltID partnerModParent = _partnerZoneId;
        partnerModParent.typeElement = elementInstSmplMod;
        for (int pModIdx : _sm->getSiblings(partnerModParent))
        {
            if (std::find(matchedPartnerMods.begin(), matchedPartnerMods.end(), pModIdx) != matchedPartnerMods.end())
                continue;
            EltID pModId = partnerModParent;
            pModId.indexMod = pModIdx;
            if (!_sm->isValid(pModId))
                continue;
            ModulatorData mod = readModulatorData(_sm, pModId);
            const long r = _modList->InsertItem(_modList->GetItemCount(), wxString::Format("R%d", pModIdx));
            _modList->SetItem(r, 1, A11y::toWx(describeModulatorSource(mod.srcOper)));
            _modList->SetItem(r, 2, A11y::toWx(describeModulatorSource(mod.amtSrcOper)));
            _modList->SetItem(r, 3, A11y::toWx(describeModulatorRow(mod, _isPrst) + " [R only]"));
            _modList->SetItem(r, 4, wxString::Format("%d", mod.amount));
            _modRows.push_back({partnerModParent, pModIdx, -1, true});
        }
    }

    _modList->Thaw();
    if (_modList->GetItemCount() > 0)
    {
        const long targetRow = (prevSel >= 0 && prevSel < _modList->GetItemCount()) ? prevSel : 0;
        _modList->SetItemState(targetRow, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED,
                               wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED);
    }
}

void GeneratorTablePanel::addModulator()
{
    if (_sm == nullptr)
        return;
    EltID newId = _hasZone ? _zoneId : _globalId;
    newId.typeElement = _hasZone ? (_isPrst ? elementPrstInstMod : elementInstSmplMod)
                                 : (_isPrst ? elementPrstMod : elementInstMod);
    const int createdIdx = _sm->add(newId);
    if (createdIdx < 0)
        return;

    newId.indexMod = createdIdx;
    AttributeValue v{};
    v.sfModValue = SFModulator(1, typeLinear, false, false);
    _sm->set(newId, champ_sfModSrcOper, v);
    v = AttributeValue{};
    v.wValue = static_cast<uint16_t>(champ_initialAttenuation);
    _sm->set(newId, champ_sfModDestOper, v);
    v = AttributeValue{};
    v.shValue = 0;
    _sm->set(newId, champ_modAmount, v);

    populateModulators();
    long createdRow = _modList->GetItemCount() - 1;
    for (long i = 0; i < static_cast<long>(_modRows.size()); ++i)
    {
        if (!_modRows[static_cast<size_t>(i)].isRightOnly && _modRows[static_cast<size_t>(i)].modIndex == createdIdx)
        {
            createdRow = i;
            break;
        }
    }
    A11y::restoreListFocus(_modList, createdRow);
    if (editModulatorAtRow(createdRow, false))
    {
        bool partnerAdded = false;
        if (_hasZone && _hasPartnerZone && _sm->isValid(_partnerZoneId))
        {
            EltID partnerMod = _partnerZoneId;
            partnerMod.typeElement = elementInstSmplMod;
            const int partnerCreated = _sm->add(partnerMod);
            if (partnerCreated >= 0)
            {
                partnerMod.indexMod = partnerCreated;
                _sm->set(partnerMod, champ_sfModSrcOper, _sm->get(newId, champ_sfModSrcOper));
                _sm->set(partnerMod, champ_sfModAmtSrcOper, _sm->get(newId, champ_sfModAmtSrcOper));
                _sm->set(partnerMod, champ_sfModDestOper, _sm->get(newId, champ_sfModDestOper));
                _sm->set(partnerMod, champ_modAmount, _sm->get(newId, champ_modAmount));
                partnerAdded = true;
            }
        }
        _sm->endEditing("modulator:add");
        populateModulators();
        A11y::restoreListFocus(_modList, createdRow);
        if (_onAnnounce)
            _onAnnounce(partnerAdded ? "Modulator added to both L and R zones." : "Modulator added.");
    }
    else
    {
        _sm->revertNewEditing();
        populateModulators();
        A11y::restoreListFocus(_modList, createdRow - 1);
        if (_onAnnounce)
            _onAnnounce("Add modulator cancelled.");
    }
}

bool GeneratorTablePanel::editModulatorAtRow(long row, bool commitImmediately)
{
    if (_sm == nullptr || row < 0 || row >= static_cast<long>(_modRows.size()))
        return false;

    const ModRowEntry entry = _modRows[static_cast<size_t>(row)];
    EltID modId = entry.ownerZoneId;
    modId.indexMod = entry.modIndex;
    if (!_sm->isValid(modId))
        return false;

    const auto &destOptions = Attribute::getAttributeListForMod(_isPrst);
    const ModulatorData origMod = readModulatorData(_sm, modId);
    const AttributeType curDest = static_cast<AttributeType>(origMod.destOper);
    const int curAmt = origMod.amount;

    const bool pairedModTarget = (commitImmediately && _hasZone && _hasPartnerZone && !entry.isRightOnly &&
                                  entry.partnerModIndex >= 0 && _sm->isValid(_partnerZoneId));
    const wxString modTargetLabel = (_hasZone && _hasPartnerZone)
        ? (entry.isRightOnly ? wxString("Target: Right Zone Only")
                             : (pairedModTarget || !commitImmediately ? wxString("Target: Stereo Zone (L + R)")
                                                                      : wxString("Target: Left Zone Only (no matching Right modulator)")))
        : (_hasZone ? wxString("Target: Selected Zone") : wxString("Target: Global Zone"));

    wxDialog dlg(this, wxID_ANY, "Edit Modulator", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE);
    A11y::applySystemTheme(&dlg);
    A11y::installSysColourHandler(&dlg);
    auto * sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(new wxStaticText(&dlg, wxID_ANY, modTargetLabel), 0, wxALL, 10);
    auto * grid = new wxFlexGridSizer(2, 8, 8);
    grid->AddGrowableCol(1, 1);

    wxArrayString destChoices;
    int destSel = 0;
    for (size_t i = 0; i < destOptions.size(); ++i)
    {
        destChoices.Add(A11y::toWx(Attribute::getDescription(destOptions[i], _isPrst)));
        if (destOptions[i] == curDest)
            destSel = static_cast<int>(i);
    }
    auto * choDest = A11y::addChoiceField(&dlg, grid, "&Destination Parameter:", destChoices);
    if (!destChoices.IsEmpty())
        choDest->SetSelection(destSel);

    auto * spinAmt = A11y::addSpinField(&dlg, grid, "&Modulation Amount:", -32768, 32767, curAmt);

    sizer->Add(grid, 0, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, 10);
    sizer->Add(dlg.CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxALL | wxEXPAND, 10);
    dlg.SetSizerAndFit(sizer);
    dlg.CentreOnParent();
    dlg.Bind(wxEVT_INIT_DIALOG, [choDest](wxInitDialogEvent &) {
        choDest->SetFocus();
    });

    bool partnerUpdated = false;
    const bool accepted = (dlg.ShowModal() == wxID_OK);
    if (accepted)
    {
        const int selIdx = choDest->GetSelection();
        if (selIdx >= 0 && selIdx < static_cast<int>(destOptions.size()))
        {
            AttributeValue v{};
            v.wValue = static_cast<uint16_t>(destOptions[static_cast<size_t>(selIdx)]);
            _sm->set(modId, champ_sfModDestOper, v);
        }
        AttributeValue amtVal{};
        amtVal.shValue = static_cast<int16_t>(spinAmt->GetValue());
        _sm->set(modId, champ_modAmount, amtVal);
        if (commitImmediately)
        {
            if (pairedModTarget)
            {
                EltID pModId = _partnerZoneId;
                pModId.typeElement = elementInstSmplMod;
                pModId.indexMod = entry.partnerModIndex;
                if (_sm->isValid(pModId))
                {
                    if (selIdx >= 0 && selIdx < static_cast<int>(destOptions.size()))
                    {
                        AttributeValue v{};
                        v.wValue = static_cast<uint16_t>(destOptions[static_cast<size_t>(selIdx)]);
                        _sm->set(pModId, champ_sfModDestOper, v);
                    }
                    _sm->set(pModId, champ_modAmount, amtVal);
                    partnerUpdated = true;
                }
            }
            _sm->endEditing("modulator:edit");
            populateModulators();
        }
    }

    if (commitImmediately)
    {
        A11y::restoreListFocus(_modList, row);
        if (_onAnnounce && accepted)
        {
            if (partnerUpdated)
                _onAnnounce("Modulator updated for both L and R zones.");
            else if (_hasZone && _hasPartnerZone)
                _onAnnounce(entry.isRightOnly ? "Modulator updated on Right zone only."
                                              : "Modulator updated on Left zone only.");
            else
                _onAnnounce("Modulator updated.");
        }
    }
    return accepted;
}

void GeneratorTablePanel::deleteModulatorAtRow(long row)
{
    if (_sm == nullptr || row < 0 || row >= static_cast<long>(_modRows.size()))
        return;

    const ModRowEntry entry = _modRows[static_cast<size_t>(row)];
    EltID modId = entry.ownerZoneId;
    modId.indexMod = entry.modIndex;
    if (!_sm->isValid(modId))
        return;

    _sm->remove(modId);
    bool partnerDeleted = false;
    if (_hasZone && _hasPartnerZone && !entry.isRightOnly && entry.partnerModIndex >= 0 && _sm->isValid(_partnerZoneId))
    {
        EltID pModId = _partnerZoneId;
        pModId.typeElement = elementInstSmplMod;
        pModId.indexMod = entry.partnerModIndex;
        if (_sm->isValid(pModId))
        {
            _sm->remove(pModId);
            partnerDeleted = true;
        }
    }
    _sm->endEditing("modulator:delete");
    populateModulators();
    A11y::restoreListFocus(_modList, row);
    if (_onAnnounce)
    {
        if (partnerDeleted)
            _onAnnounce("Modulator deleted from both L and R zones.");
        else if (_hasZone && _hasPartnerZone)
            _onAnnounce(entry.isRightOnly ? "Modulator deleted from Right zone only."
                                          : "Modulator deleted from Left zone only.");
        else
            _onAnnounce("Modulator deleted.");
    }
}
