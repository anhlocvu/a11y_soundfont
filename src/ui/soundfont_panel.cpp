/***************************************************************************
**  a11y_soundfont - SoundFont Tab Workspace Panel                        **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#include "soundfont_panel.h"
#include "a11y_helpers.h"
#include "duplicator.h"
#include "generator_table.h"
#include "instprst.h"
#include "sample_editor.h"
#include "smpl.h"
#include "soundfont.h"
#include "soundfontbinder.h"
#include "soundfontmanager.h"
#include "soundfonts.h"
#include "soundfont_tree.h"
#include "synth.h"
#include "tool_dialog.h"
#include "toolregistry.h"
#include "utils.h"
#include <algorithm>
#include <cstdlib>
#include <filesystem>

SoundfontPanel::SoundfontPanel(wxWindow * parent,
                               SoundfontManager * sm,
                               Synth * synth,
                               int sf2Index,
                               std::function<void(const EltID &)> onSelectionChanged,
                               std::function<void(const wxString &)> onAnnounce,
                               std::function<void()> onRequestCycleNextPane,
                               std::function<void(const EltID &, bool)> onActivateAudition,
                               std::function<void(const EltID &)> onAuditionStateChanged) :
    wxPanel(parent, wxID_ANY),
    _sm(sm),
    _synth(synth),
    _sf2Index(sf2Index),
    _onSelectionChanged(std::move(onSelectionChanged)),
    _onAnnounce(std::move(onAnnounce)),
    _onRequestCycleNextPane(std::move(onRequestCycleNextPane)),
    _onActivateAudition(std::move(onActivateAudition)),
    _onAuditionStateChanged(std::move(onAuditionStateChanged)),
    _currentId(elementSf2, sf2Index)
{
    SetName("SoundFont Workspace");
    A11y::applySystemTheme(this);

    auto * root = new wxBoxSizer(wxVERTICAL);
    _splitter = new wxSplitterWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                     wxSP_3D | wxSP_LIVE_UPDATE);
    _splitter->SetMinimumPaneSize(220);

    _treePanel = new SoundfontTreePanel(
        _splitter, _sm, _sf2Index,
        [this](const EltID &id) { onTreeSelectionChanged(id); },
        [this](const EltID &id) {
            if (id.typeElement == elementSmpl || id.typeElement == elementInst ||
                id.typeElement == elementInstSmpl || id.typeElement == elementPrst ||
                id.typeElement == elementPrstInst)
            {
                const bool stereoGroup = (_treePanel != nullptr && _treePanel->isStereoGroupSelected());
                if (_onActivateAudition)
                {
                    _onActivateAudition(id, stereoGroup);
                }
                else if (_synth != nullptr)
                {
                    _synth->stop(true, true);
                    _synth->setStereo(stereoGroup);
                    const int key = (id.typeElement == elementSmpl) ? -1 : 60;
                    _synth->play(id, -1, key, 100);
                    if (_onAnnounce)
                        _onAnnounce("Auditioning selected element.");
                }
            }
        },
        [this]() { deleteSelectedElement(); },
        _onAnnounce);

    _detailContainer = new wxPanel(_splitter, wxID_ANY);
    _detailContainer->SetName("Editor Detail Pane");
    A11y::applySystemTheme(_detailContainer);
    _detailSizer = new wxBoxSizer(wxVERTICAL);

    // 1. General SF2 Metadata Pane
    _generalPane = new wxPanel(_detailContainer, wxID_ANY);
    _generalPane->SetName("SoundFont Information");
    A11y::applySystemTheme(_generalPane);
    auto * genRoot = new wxBoxSizer(wxVERTICAL);
    auto * genGrid = new wxFlexGridSizer(2, 8, 8);
    genGrid->AddGrowableCol(1, 1);

    _txtSfName = A11y::addTextField(_generalPane, genGrid, "SoundFont Titl&e:");
    _txtSfAuthor = A11y::addTextField(_generalPane, genGrid, "Aut&hor / Engineer:");
    _txtSfCopyright = A11y::addTextField(_generalPane, genGrid, "Copyri&ght:");
    _txtSfProduct = A11y::addTextField(_generalPane, genGrid, "Prod&uct:");
    _txtSfComments = A11y::addTextField(_generalPane, genGrid, "Co&mments:", "",
                                        wxTE_MULTILINE, wxSize(-1, 110));

    genRoot->Add(genGrid, 1, wxALL | wxEXPAND, 10);
    auto * btnApplyMeta = new wxButton(_generalPane, wxID_ANY, "Appl&y SoundFont Metadata");
    genRoot->Add(btnApplyMeta, 0, wxLEFT | wxRIGHT | wxBOTTOM, 10);
    _generalPane->SetSizer(genRoot);

    btnApplyMeta->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { applyGeneralMetadata(); });

    // 2. Sample Editor Pane
    _samplePanel = new SampleEditorPanel(
        _detailContainer, _sm, _synth, _onAnnounce, _onAuditionStateChanged,
        [this](const EltID &id) {
            if (_treePanel != nullptr)
                _treePanel->refreshSamplePresentation(id);
        });

    // 3. Instrument / Preset Header + Generator Table Wrapper
    _mappingWrapper = new wxPanel(_detailContainer, wxID_ANY);
    _mappingWrapper->SetName("Instrument and Preset Editor");
    A11y::applySystemTheme(_mappingWrapper);
    auto * mapSizer = new wxBoxSizer(wxVERTICAL);

    _instPrstHeader = new wxPanel(_mappingWrapper, wxID_ANY);
    A11y::applySystemTheme(_instPrstHeader);
    auto * hdrRow = new wxBoxSizer(wxHORIZONTAL);
    auto * nameLbl = new wxStaticText(_instPrstHeader, wxID_ANY, "Element &Name:");
    _txtItemName = new wxTextCtrl(_instPrstHeader, wxID_ANY, "", wxDefaultPosition, wxSize(180, -1));
    A11y::setAccessibleName(_txtItemName, "Element Name");
    auto * bankLbl = new wxStaticText(_instPrstHeader, wxID_ANY, "Ban&k:");
    _txtBank = new wxTextCtrl(_instPrstHeader, wxID_ANY, "0", wxDefaultPosition, wxSize(52, -1));
    A11y::setAccessibleName(_txtBank, "Bank");
    auto * prstLbl = new wxStaticText(_instPrstHeader, wxID_ANY, "Prese&t:");
    _txtPreset = new wxTextCtrl(_instPrstHeader, wxID_ANY, "0", wxDefaultPosition, wxSize(52, -1));
    A11y::setAccessibleName(_txtPreset, "Preset");
    _btnApplyItemHeader = new wxButton(_instPrstHeader, wxID_ANY, "&Update Header");

    hdrRow->Add(nameLbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
    hdrRow->Add(_txtItemName, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
    hdrRow->Add(bankLbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
    hdrRow->Add(_txtBank, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    hdrRow->Add(prstLbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
    hdrRow->Add(_txtPreset, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    hdrRow->Add(_btnApplyItemHeader, 0, wxALIGN_CENTER_VERTICAL);
    _instPrstHeader->SetSizer(hdrRow);
    _btnApplyItemHeader->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { applyHeaderProperties(); });

    _genPanel = new GeneratorTablePanel(
        _mappingWrapper, _sm, _onAnnounce,
        [this](const EltID &id) {
            if (_treePanel != nullptr)
                _treePanel->refreshSamplePresentation(id);
        });
    mapSizer->Add(_instPrstHeader, 0, wxALL | wxEXPAND, 6);
    mapSizer->Add(_genPanel, 1, wxEXPAND);
    _mappingWrapper->SetSizer(mapSizer);

    _detailSizer->Add(_generalPane, 1, wxEXPAND);
    _detailSizer->Add(_samplePanel, 1, wxEXPAND);
    _detailSizer->Add(_mappingWrapper, 1, wxEXPAND);
    _detailContainer->SetSizer(_detailSizer);

    _splitter->SplitVertically(_treePanel, _detailContainer, 340);
    root->Add(_splitter, 1, wxEXPAND);
    SetSizer(root);

    onTreeSelectionChanged(EltID(elementSf2, _sf2Index));
}

EltID SoundfontPanel::selectedId() const
{
    return _treePanel ? _treePanel->selectedId() : _currentId;
}

IdList SoundfontPanel::selectedIds() const
{
    if (_treePanel != nullptr)
        return _treePanel->selectedIds();
    return _currentId.typeElement != elementUnknown ? IdList(_currentId) : IdList{};
}

void SoundfontPanel::refreshAll(const EltID &preferId, bool preferStereoGroup)
{
    if (_treePanel != nullptr)
        _treePanel->rebuildTree(preferId.typeElement != elementUnknown ? preferId : selectedId(),
                                preferStereoGroup);
}

void SoundfontPanel::focusTreePane()
{
    if (_treePanel != nullptr)
        _treePanel->focusTree();
}

void SoundfontPanel::focusEditorPane()
{
    if (_samplePanel != nullptr && _samplePanel->IsShown())
        _samplePanel->focusPrimaryField();
    else if (_mappingWrapper != nullptr && _mappingWrapper->IsShown())
    {
        if (_txtItemName != nullptr)
            _txtItemName->SetFocus();
        else if (_genPanel != nullptr)
            _genPanel->focusPrimaryControl();
    }
    else if (_txtSfName != nullptr)
        _txtSfName->SetFocus();
}

bool SoundfontPanel::isTreeFocused() const
{
    wxWindow * focused = wxWindow::FindFocus();
    return focused != nullptr && _treePanel != nullptr &&
           (focused == _treePanel || focused->GetParent() == _treePanel);
}

bool SoundfontPanel::isEditorFocused() const
{
    wxWindow * focused = wxWindow::FindFocus();
    if (focused == nullptr || _detailContainer == nullptr)
        return false;
    for (wxWindow * w = focused; w != nullptr; w = w->GetParent())
    {
        if (w == _detailContainer)
            return true;
    }
    return false;
}

void SoundfontPanel::showDetailPane(wxWindow * pane)
{
    _generalPane->Show(pane == _generalPane);
    _samplePanel->Show(pane == _samplePanel);
    _mappingWrapper->Show(pane == _mappingWrapper);
    _detailContainer->Layout();
}

void SoundfontPanel::onTreeSelectionChanged(const EltID &id)
{
    _currentId = id;
    if (_generalPane == nullptr || _samplePanel == nullptr || _mappingWrapper == nullptr)
        return;

    switch (id.typeElement)
    {
    case elementSmpl:
    {
        const EltID partner = (_treePanel != nullptr && _treePanel->isStereoGroupSelected())
            ? _treePanel->selectedStereoPartner()
            : EltID(elementUnknown);
        _samplePanel->loadSample(id, partner);
        showDetailPane(_samplePanel);
        break;
    }
    case elementInst:
    case elementInstSmpl:
    case elementPrst:
    case elementPrstInst:
    {
        const EltID partner = (id.typeElement == elementInstSmpl && _treePanel != nullptr &&
                               _treePanel->isStereoGroupSelected())
            ? _treePanel->selectedStereoPartner()
            : EltID(elementUnknown);
        loadHeaderProperties(id);
        _genPanel->loadElement(id, partner);
        showDetailPane(_mappingWrapper);
        break;
    }
    default:
        loadGeneralMetadata();
        showDetailPane(_generalPane);
        break;
    }

    if (_onSelectionChanged)
        _onSelectionChanged(id);
}

void SoundfontPanel::loadGeneralMetadata()
{
    if (_sm == nullptr)
        return;
    EltID sfId(elementSf2, _sf2Index);
    if (!_sm->isValid(sfId))
        return;
    _txtSfName->SetValue(A11y::toWx(_sm->getQstr(sfId, champ_name)));
    _txtSfAuthor->SetValue(A11y::toWx(_sm->getQstr(sfId, champ_IENG)));
    _txtSfCopyright->SetValue(A11y::toWx(_sm->getQstr(sfId, champ_ICOP)));
    _txtSfProduct->SetValue(A11y::toWx(_sm->getQstr(sfId, champ_IPRD)));
    _txtSfComments->SetValue(A11y::toWx(_sm->getQstr(sfId, champ_ICMT)));
}

void SoundfontPanel::applyGeneralMetadata()
{
    if (_sm == nullptr)
        return;
    EltID sfId(elementSf2, _sf2Index);
    if (!_sm->isValid(sfId))
        return;
    _sm->set(sfId, champ_name, A11y::toUtf8(_txtSfName->GetValue()));
    _sm->set(sfId, champ_IENG, A11y::toUtf8(_txtSfAuthor->GetValue()));
    _sm->set(sfId, champ_ICOP, A11y::toUtf8(_txtSfCopyright->GetValue()));
    _sm->set(sfId, champ_IPRD, A11y::toUtf8(_txtSfProduct->GetValue()));
    _sm->set(sfId, champ_ICMT, A11y::toUtf8(_txtSfComments->GetValue()));
    _sm->endEditing("soundfont:metadata");
    if (_onAnnounce)
        _onAnnounce("SoundFont metadata updated.");
}

void SoundfontPanel::loadHeaderProperties(const EltID &id)
{
    if (_sm == nullptr)
        return;
    const bool isPrst = id.isPrst();
    EltID parentId(isPrst ? elementPrst : elementInst, id.indexSf2, id.indexElt);
    if (!_sm->isValid(parentId))
        return;

    _txtItemName->SetValue(A11y::toWx(_sm->getQstr(parentId, champ_name)));
    _txtBank->Enable(isPrst);
    _txtPreset->Enable(isPrst);
    if (isPrst)
    {
        _txtBank->SetValue(wxString::Format("%u", _sm->get(parentId, champ_wBank).wValue));
        _txtPreset->SetValue(wxString::Format("%u", _sm->get(parentId, champ_wPreset).wValue));
    }
    else
    {
        _txtBank->SetValue("-");
        _txtPreset->SetValue("-");
    }
}

void SoundfontPanel::applyHeaderProperties()
{
    if (_sm == nullptr)
        return;
    const bool isPrst = _currentId.isPrst();
    EltID parentId(isPrst ? elementPrst : elementInst, _currentId.indexSf2, _currentId.indexElt);
    if (!_sm->isValid(parentId))
        return;

    _sm->set(parentId, champ_name, A11y::toUtf8(_txtItemName->GetValue()));
    if (isPrst)
    {
        long bank = 0, preset = 0;
        if (!_txtBank->GetValue().ToLong(&bank) || bank < 0 || bank > 128)
        {
            if (_onAnnounce)
                _onAnnounce("Invalid Bank number (enter 0 to 128).");
            _txtBank->SetFocus();
            return;
        }
        if (!_txtPreset->GetValue().ToLong(&preset) || preset < 0 || preset > 127)
        {
            if (_onAnnounce)
                _onAnnounce("Invalid Preset number (enter 0 to 127).");
            _txtPreset->SetFocus();
            return;
        }
        AttributeValue v{};
        v.wValue = static_cast<uint16_t>(bank);
        _sm->set(parentId, champ_wBank, v);
        v.wValue = static_cast<uint16_t>(preset);
        _sm->set(parentId, champ_wPreset, v);
    }
    _sm->endEditing("mapping:header");
    refreshAll(_currentId);
    if (_onAnnounce)
        _onAnnounce("Element header updated.");
}

void SoundfontPanel::createNewInstrument()
{
    if (_sm == nullptr)
        return;
    wxTextEntryDialog dlg(this, "Enter name for the new Instrument (max 20 characters for SF2):",
                          "New Instrument", "New Instrument");
    if (dlg.ShowModal() != wxID_OK)
        return;
    const int instIdx = _sm->add(EltID(elementInst, _sf2Index));
    if (instIdx < 0)
        return;
    EltID id(elementInst, _sf2Index, instIdx);
    _sm->set(id, champ_name, A11y::toUtf8(dlg.GetValue()));
    _sm->endEditing("instrument:new");
    refreshAll(id);
    if (_onAnnounce)
        _onAnnounce(wxString::Format("Created instrument %s.", dlg.GetValue()));
}

void SoundfontPanel::createNewPreset()
{
    if (_sm == nullptr)
        return;
    wxTextEntryDialog dlg(this, "Enter name for the new Preset:", "New Preset", "New Preset");
    if (dlg.ShowModal() != wxID_OK)
        return;

    int bank = 0, preset = 0;
    _sm->firstAvailablePresetBank(EltID(elementSf2, _sf2Index), bank, preset);
    const int prstIdx = _sm->add(EltID(elementPrst, _sf2Index));
    if (prstIdx < 0)
        return;

    EltID id(elementPrst, _sf2Index, prstIdx);
    _sm->set(id, champ_name, A11y::toUtf8(dlg.GetValue()));
    AttributeValue v{};
    v.wValue = static_cast<uint16_t>(std::max(0, bank));
    _sm->set(id, champ_wBank, v);
    v.wValue = static_cast<uint16_t>(std::max(0, preset));
    _sm->set(id, champ_wPreset, v);
    _sm->endEditing("preset:new");
    refreshAll(id);
    if (_onAnnounce)
        _onAnnounce(wxString::Format("Created preset %03d:%03d %s.", bank, preset, dlg.GetValue()));
}

void SoundfontPanel::importAudioSamples(const wxArrayString &paths)
{
    if (_sm == nullptr || paths.IsEmpty())
        return;

    EltID firstImported(elementUnknown);
    bool firstIsStereo = false;
    int count = 0;
    for (const wxString &wxPath : paths)
    {
        const std::string utf8Path = A11y::toUtf8(wxPath);
        Sound probe;
        if (!probe.setFileName(utf8Path, true))
            continue;

        const uint32_t channels = std::max<uint32_t>(1, probe.getUInt32(champ_wChannels));
        const std::string stem = Utils::pathToUtf8(Utils::pathFromUtf8(utf8Path).stem());

        if (channels == 1)
        {
            const int smplIdx = _sm->add(EltID(elementSmpl, _sf2Index));
            if (smplIdx >= 0)
            {
                EltID id(elementSmpl, _sf2Index, smplIdx);
                if (Sound * snd = _sm->getSound(id))
                {
                    snd->setFileName(utf8Path, true);
                    snd->loadSample();
                    _sm->set(id, champ_name, A11y::truncateUtf8(stem, 20));
                    if (firstImported.typeElement == elementUnknown)
                        firstImported = id;
                    ++count;
                }
            }
        }
        else
        {
            const int leftIdx = _sm->add(EltID(elementSmpl, _sf2Index));
            const int rightIdx = _sm->add(EltID(elementSmpl, _sf2Index));
            if (leftIdx >= 0 && rightIdx >= 0)
            {
                EltID idL(elementSmpl, _sf2Index, leftIdx);
                EltID idR(elementSmpl, _sf2Index, rightIdx);
                Sound * sndL = _sm->getSound(idL);
                Sound * sndR = _sm->getSound(idR);
                if (sndL != nullptr && sndR != nullptr)
                {
                    sndL->setFileName(utf8Path, true);
                    AttributeValue chVal{};
                    chVal.wValue = 0;
                    _sm->set(idL, champ_wChannel, chVal);
                    sndL->loadSample(true);
                    _sm->set(idL, champ_name, A11y::truncateUtf8(stem, 18) + "_L");

                    sndR->setFileName(utf8Path, true);
                    chVal.wValue = 1;
                    _sm->set(idR, champ_wChannel, chVal);
                    sndR->loadSample(true);
                    _sm->set(idR, champ_name, A11y::truncateUtf8(stem, 18) + "_R");

                    AttributeValue linkVal{};
                    linkVal.sfLinkValue = leftSample;
                    _sm->set(idL, champ_sfSampleType, linkVal);
                    linkVal.sfLinkValue = rightSample;
                    _sm->set(idR, champ_sfSampleType, linkVal);

                    AttributeValue idxVal{};
                    idxVal.wValue = static_cast<uint16_t>(rightIdx);
                    _sm->set(idL, champ_wSampleLink, idxVal);
                    idxVal.wValue = static_cast<uint16_t>(leftIdx);
                    _sm->set(idR, champ_wSampleLink, idxVal);

                    if (firstImported.typeElement == elementUnknown)
                    {
                        firstImported = idL;
                        firstIsStereo = true;
                    }
                    count += 2;
                }
            }
        }
    }

    _sm->endEditing("sample:import");
    refreshAll(firstImported, firstIsStereo);
    focusTreePane();
    if (_onAnnounce)
        _onAnnounce(wxString::Format("Imported %d sample(s).", count));
}

void SoundfontPanel::bindSelectedSampleToInstrument()
{
    if (_sm == nullptr)
        return;
    const IdList sel = selectedIds();
    if (sel.empty())
    {
        if (_onAnnounce)
            _onAnnounce("Select one or more Samples in the tree first to bind to an Instrument.");
        return;
    }
    for (const EltID &id : sel)
    {
        if (id.typeElement != elementSmpl)
        {
            if (_onAnnounce)
                _onAnnounce("Select only Samples to bind to an Instrument (press Escape to clear selection).");
            return;
        }
    }

    Soundfont * sf = _sm->getSoundfonts()->getSoundfont(_sf2Index);
    if (sf == nullptr)
        return;

    wxArrayString choices;
    std::vector<int> instIndices;
    const auto &insts = sf->getInstruments();
    for (int i = 0; i < insts.positionCount(); ++i)
    {
        InstPrst * inst = insts.atPosition(i);
        if (inst != nullptr && !inst->isHidden())
        {
            choices.Add(A11y::toWx(inst->display()));
            instIndices.push_back(inst->getId().indexElt);
        }
    }

    int targetInstIdx = -1;
    bool autoCreatedInst = false;
    if (choices.IsEmpty())
    {
        targetInstIdx = _sm->add(EltID(elementInst, _sf2Index));
        if (targetInstIdx >= 0)
        {
            _sm->set(EltID(elementInst, _sf2Index, targetInstIdx), champ_name, _sm->getQstr(sel.front(), champ_name));
            autoCreatedInst = true;
        }
    }
    else
    {
        const wxString prompt = wxString::Format("Choose destination Instrument for %zu %s:",
                                                 sel.size(), sel.size() == 1 ? "sample" : "samples");
        wxSingleChoiceDialog dlg(this, prompt, "Bind Sample to Instrument", choices);
        if (dlg.ShowModal() != wxID_OK)
            return;
        const int choiceIdx = dlg.GetSelection();
        if (choiceIdx < 0 || choiceIdx >= static_cast<int>(instIndices.size()))
            return;
        targetInstIdx = instIndices[static_cast<size_t>(choiceIdx)];
    }

    if (targetInstIdx < 0)
        return;

    const BatchBindResult res = SoundfontBinder::bindSamplesToInstrument(_sm, _sf2Index, sel, targetInstIdx, true);
    if (res.success)
    {
        if (_treePanel != nullptr)
            _treePanel->unmarkIds(sel);
        const EltID targetSel = res.createdZones.empty()
            ? EltID(elementInst, _sf2Index, targetInstIdx)
            : res.createdZones.front();
        const bool targetIsStereoGroup = !res.createdZones.empty() &&
            SoundfontBinder::findStereoPartnerZone(_sm, targetSel);
        refreshAll(targetSel, targetIsStereoGroup);
    }
    else if (autoCreatedInst)
    {
        _sm->revertNewEditing();
    }
    if (_onAnnounce)
        _onAnnounce(A11y::toWx(res.message));
}

void SoundfontPanel::bindSelectedInstrumentToPreset()
{
    if (_sm == nullptr)
        return;
    const IdList sel = selectedIds();
    if (sel.empty())
    {
        if (_onAnnounce)
            _onAnnounce("Select one or more Instruments in the tree first to bind to a Preset.");
        return;
    }
    for (const EltID &id : sel)
    {
        if (id.typeElement != elementInst)
        {
            if (_onAnnounce)
                _onAnnounce("Select only Instruments to bind to a Preset (press Escape to clear selection).");
            return;
        }
    }

    Soundfont * sf = _sm->getSoundfonts()->getSoundfont(_sf2Index);
    if (sf == nullptr)
        return;

    wxArrayString choices;
    std::vector<int> prstIndices;
    const auto &prsts = sf->getPresets();
    for (int i = 0; i < prsts.positionCount(); ++i)
    {
        InstPrst * prst = prsts.atPosition(i);
        if (prst != nullptr && !prst->isHidden())
        {
            choices.Add(wxString::Format("%03d:%03d %s",
                                         prst->getExtraField(champ_wBank),
                                         prst->getExtraField(champ_wPreset),
                                         A11y::toWx(prst->getName())));
            prstIndices.push_back(prst->getId().indexElt);
        }
    }

    int targetPrstIdx = -1;
    bool autoCreatedPrst = false;
    if (choices.IsEmpty())
    {
        targetPrstIdx = _sm->add(EltID(elementPrst, _sf2Index));
        if (targetPrstIdx >= 0)
        {
            EltID pId(elementPrst, _sf2Index, targetPrstIdx);
            _sm->set(pId, champ_name, _sm->getQstr(sel.front(), champ_name));
            int bank = 0, preset = 0;
            _sm->firstAvailablePresetBank(EltID(elementSf2, _sf2Index), bank, preset);
            AttributeValue v{};
            v.wValue = static_cast<uint16_t>(std::max(0, bank));
            _sm->set(pId, champ_wBank, v);
            v.wValue = static_cast<uint16_t>(std::max(0, preset));
            _sm->set(pId, champ_wPreset, v);
            autoCreatedPrst = true;
        }
    }
    else
    {
        const wxString prompt = wxString::Format("Choose destination Preset for %zu %s:",
                                                 sel.size(), sel.size() == 1 ? "instrument" : "instruments");
        wxSingleChoiceDialog dlg(this, prompt, "Bind Instrument to Preset", choices);
        if (dlg.ShowModal() != wxID_OK)
            return;
        const int choiceIdx = dlg.GetSelection();
        if (choiceIdx < 0 || choiceIdx >= static_cast<int>(prstIndices.size()))
            return;
        targetPrstIdx = prstIndices[static_cast<size_t>(choiceIdx)];
    }

    if (targetPrstIdx < 0)
        return;

    const BatchBindResult res = SoundfontBinder::bindInstrumentsToPreset(_sm, _sf2Index, sel, targetPrstIdx, true);
    if (res.success)
    {
        if (_treePanel != nullptr)
            _treePanel->unmarkIds(sel);
        refreshAll(res.createdZones.empty() ? EltID(elementPrst, _sf2Index, targetPrstIdx) : res.createdZones.front());
    }
    else if (autoCreatedPrst)
    {
        _sm->revertNewEditing();
    }
    if (_onAnnounce)
        _onAnnounce(A11y::toWx(res.message));
}

void SoundfontPanel::deleteSelectedElement()
{
    if (_sm == nullptr || _treePanel == nullptr)
        return;
    const IdList sel = selectedIds();
    if (sel.empty())
    {
        if (_onAnnounce)
            _onAnnounce("Only Samples, Instruments, Presets, or Zones can be deleted.");
        return;
    }

    bool neighborIsGroup = false;
    const EltID neighborId = _treePanel->findSurvivingNeighbor(sel, &neighborIsGroup);

    if (_synth != nullptr)
        _synth->stopImmediate();
    if (_onAuditionStateChanged)
        _onAuditionStateChanged(EltID(elementUnknown));

    const BatchDeleteResult res = SoundfontBinder::deleteElements(_sm, sel, true);
    if (res.deletedCount > 0)
    {
        _treePanel->unmarkIds(sel);
        refreshAll(neighborId, neighborIsGroup);
        focusTreePane();
    }
    if (_onAnnounce)
        _onAnnounce(A11y::toWx(res.message));
}

void SoundfontPanel::duplicateSelectedElement()
{
    if (_sm == nullptr)
        return;
    const EltID id = selectedId();
    if (id.typeElement != elementSmpl && id.typeElement != elementInst &&
        id.typeElement != elementInstSmpl && id.typeElement != elementPrst)
    {
        if (_onAnnounce)
            _onAnnounce("Select a Sample, Instrument, Zone, or Preset to duplicate.");
        return;
    }

    if (id.typeElement == elementInstSmpl && _treePanel != nullptr && _treePanel->isStereoGroupSelected())
    {
        EltID partnerId = _treePanel->selectedStereoPartner();
        if (partnerId.typeElement == elementInstSmpl && _sm->isValid(partnerId))
        {
            Duplicator dup;
            dup.setNonInteractive();
            const EltID copyL = dup.duplicate(id);
            dup.duplicate(partnerId);
            _sm->endEditing("element:duplicate");
            refreshAll(copyL, true);
            if (_onAnnounce)
                _onAnnounce("Stereo zone group duplicated.");
            return;
        }
    }

    if (id.typeElement == elementSmpl && _treePanel != nullptr && _treePanel->isStereoGroupSelected())
    {
        EltID partnerId = _treePanel->selectedStereoPartner();
        if (partnerId.typeElement == elementSmpl && _sm->isValid(partnerId))
        {
            Duplicator dup;
            dup.setNonInteractive();
            const EltID copyL = dup.duplicate(id);
            const EltID copyR = dup.duplicate(partnerId);
            if (copyL.typeElement == elementSmpl && copyR.typeElement == elementSmpl)
            {
                const SFSampleLink origL = _sm->get(id, champ_sfSampleType).sfLinkValue;
                const SFSampleLink origR = _sm->get(partnerId, champ_sfSampleType).sfLinkValue;
                AttributeValue val{};
                val.sfLinkValue = (origL == RomLeftSample || origL == RomRightSample || origL == RomLinkedSample)
                    ? (origL == RomLinkedSample ? RomLinkedSample : RomLeftSample)
                    : (origL == linkedSample ? linkedSample : leftSample);
                _sm->set(copyL, champ_sfSampleType, val);
                val.wValue = static_cast<uint16_t>(copyR.indexElt);
                _sm->set(copyL, champ_wSampleLink, val);

                val.sfLinkValue = (origR == RomLeftSample || origR == RomRightSample || origR == RomLinkedSample)
                    ? (origR == RomLinkedSample ? RomLinkedSample : RomRightSample)
                    : (origR == linkedSample ? linkedSample : rightSample);
                _sm->set(copyR, champ_sfSampleType, val);
                val.wValue = static_cast<uint16_t>(copyL.indexElt);
                _sm->set(copyR, champ_wSampleLink, val);
            }
            _sm->endEditing("element:duplicate");
            refreshAll(copyL, true);
            if (_onAnnounce)
                _onAnnounce("Stereo sample group duplicated.");
            return;
        }
    }

    Duplicator dup;
    dup.setNonInteractive();
    const EltID created = dup.duplicate(id);
    _sm->endEditing("element:duplicate");
    refreshAll(created);
    if (_onAnnounce)
        _onAnnounce("Element duplicated.");
}

void SoundfontPanel::runToolById(const std::string &toolId)
{
    if (_sm == nullptr)
        return;

    ToolRegistry reg;
    ITool * tool = reg.findById(toolId);
    if (tool == nullptr)
        return;

    IdList ids = selectedIds();
    const EltID sel = selectedId();
    const bool wasGroup = (_treePanel != nullptr && _treePanel->isStereoGroupSelected());
    if (ids.empty())
        ids.push_back(EltID(elementSf2, _sf2Index));

    if (!tool->isCompatible(ids))
    {
        if (_onAnnounce)
            _onAnnounce(wxString::Format("Select a compatible item first to run %s.", A11y::toWx(tool->name())));
        return;
    }

    ToolParamValues params = ToolParamValues::defaultsFrom(tool->parameters());
    if (!tool->parameters().empty())
    {
        ToolDialog dlg(this, tool);
        if (dlg.ShowModal() != wxID_OK)
            return;
        params = dlg.getValues();
    }

    if (_synth != nullptr)
        _synth->stopImmediate();
    if (_onAuditionStateChanged)
        _onAuditionStateChanged(EltID(elementUnknown));

    const ToolResult res = reg.runTool(toolId, _sm, ids, params, true);
    refreshAll(sel, wasGroup);
    if (res.message.find('\n') != std::string::npos)
        A11y::showAccessibleTextReport(this, A11y::toWx(tool->name()), A11y::toWx(res.message));
    if (_onAnnounce)
        _onAnnounce(A11y::toWx(res.message.find('\n') != std::string::npos
                               ? (tool->name() + " complete.")
                               : res.message));
}
