/***************************************************************************
**  a11y_soundfont - NVDA-accessible SoundFont Tree Panel                 **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#include "soundfont_tree.h"
#include "a11y_helpers.h"
#include "division.h"
#include "instprst.h"
#include "keynamemanager.h"
#include "sampleutils.h"
#include "smpl.h"
#include "soundfont.h"
#include "soundfontbinder.h"
#include "soundfontmanager.h"
#include "soundfonts.h"
#include "utils.h"
#include <wx/weakref.h>
#include <algorithm>
#include <vector>

SoundfontTreePanel::SoundfontTreePanel(wxWindow * parent,
                                       SoundfontManager * sm,
                                       int sf2Index,
                                       std::function<void(const EltID &)> onSelectionChanged,
                                       std::function<void(const EltID &)> onActivateAudition,
                                       std::function<void()> onRequestDelete,
                                       std::function<void(const wxString &)> onAnnounce) :
    wxPanel(parent, wxID_ANY),
    _sm(sm),
    _sf2Index(sf2Index),
    _onSelectionChanged(std::move(onSelectionChanged)),
    _onActivateAudition(std::move(onActivateAudition)),
    _onRequestDelete(std::move(onRequestDelete)),
    _onAnnounce(std::move(onAnnounce)),
    _pendingRestoreId(elementSf2, sf2Index)
{
    SetName("SoundFont Hierarchy Pane");
    A11y::applySystemTheme(this);

    auto * rootSizer = new wxBoxSizer(wxVERTICAL);

    auto * filterRow = new wxBoxSizer(wxHORIZONTAL);
    auto * filterLbl = new wxStaticText(this, wxID_ANY, "Filter T&ree:");
    _filterBox = new wxTextCtrl(this, wxID_ANY);
    A11y::setAccessibleName(_filterBox, "Filter tree");
    _btnClearFilter = new wxButton(this, wxID_ANY, "&Clear");
    A11y::setAccessibleName(_btnClearFilter, "Clear tree filter");
    filterRow->Add(filterLbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
    filterRow->Add(_filterBox, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
    filterRow->Add(_btnClearFilter, 0, wxALIGN_CENTER_VERTICAL);
    rootSizer->Add(filterRow, 0, wxALL | wxEXPAND, 6);

    _tree = new wxTreeCtrl(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                           wxTR_HAS_BUTTONS | wxTR_LINES_AT_ROOT | wxTR_SINGLE);
    A11y::setAccessibleName(_tree, "SoundFont Structure Tree");
    rootSizer->Add(_tree, 1, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, 6);
    SetSizer(rootSizer);

    if (_sm != nullptr)
    {
        _model = _sm->getModel(_sf2Index);
        if (_model != nullptr)
            _model->addListener(this);
    }

    _filterBox->Bind(wxEVT_TEXT, [this](wxCommandEvent &) {
        rebuildTree(selectedId(), isStereoGroupSelected());
        if (_onAnnounce)
        {
            const wxString f = _filterBox->GetValue().Trim();
            if (!f.IsEmpty())
            {
                const size_t totalNodes = _itemMap.size() > 4 ? _itemMap.size() - 4 : 0;
                _onAnnounce(wxString::Format("Filtered tree: %zu matching %s.",
                                             totalNodes, totalNodes == 1 ? "item" : "items"));
            }
        }
    });
    _btnClearFilter->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
        _filterBox->Clear();
        rebuildTree(selectedId(), isStereoGroupSelected());
        _filterBox->SetFocus();
        if (_onAnnounce)
            _onAnnounce("Tree filter cleared.");
    });
    _tree->Bind(wxEVT_TREE_SEL_CHANGED, [this](wxTreeEvent &ev) {
        if (_ignoreSelectionEvents)
            return;
        if (!_settingSelectionFromRange)
        {
            _inRangeSelect = false;
            _anchorKey.clear();
        }
        if (_onSelectionChanged)
        {
            auto * data = dynamic_cast<TreeItemPayload *>(_tree->GetItemData(ev.GetItem()));
            _onSelectionChanged(data ? data->id : EltID(elementUnknown));
        }
    });
    _tree->Bind(wxEVT_TREE_ITEM_ACTIVATED, [this](wxTreeEvent &ev) {
        const EltID id = elementIdForItem(ev.GetItem());
        const bool isPlayable = (id.typeElement == elementSmpl || id.typeElement == elementInst ||
                                 id.typeElement == elementInstSmpl || id.typeElement == elementPrst ||
                                 id.typeElement == elementPrstInst);
        if (isPlayable && _onActivateAudition)
            _onActivateAudition(id);
        else
            ev.Skip();
    });
    _tree->Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent &ev) {
        const int kc = ev.GetKeyCode();
        if (kc == WXK_SPACE && !ev.HasAnyModifiers())
        {
            toggleMarkCurrent();
            return;
        }
        if ((kc == WXK_UP || kc == WXK_DOWN) && ev.ShiftDown() && !ev.ControlDown() && !ev.AltDown())
        {
            rangeSelectStep(kc == WXK_DOWN);
            return;
        }
        if ((kc == 'A' || kc == 'a') && ev.ControlDown() && !ev.AltDown() && !ev.ShiftDown())
        {
            selectAllInCurrentGroup();
            return;
        }
        if (kc == WXK_ESCAPE && !ev.HasAnyModifiers() && !_markedKeys.empty())
        {
            clearMarkedSelection(true);
            return;
        }
        if (kc == WXK_DELETE && !ev.HasAnyModifiers() && _onRequestDelete)
        {
            _onRequestDelete();
            return;
        }
        ev.Skip();
    });
    _tree->Bind(wxEVT_CHAR, [this](wxKeyEvent &ev) {
        // Swallow Space so Win32 SysTreeView32 does not trigger incremental type-ahead search.
        if (ev.GetKeyCode() == WXK_SPACE && !ev.ControlDown() && !ev.AltDown())
            return;
        ev.Skip();
    });

    rebuildTree(EltID(elementSf2, _sf2Index));
}

SoundfontTreePanel::~SoundfontTreePanel()
{
    if (_model != nullptr)
        _model->removeListener(this);
}

std::string SoundfontTreePanel::makeKey(const EltID &id)
{
    return std::to_string(static_cast<int>(id.typeElement)) + ":" +
           std::to_string(id.indexSf2) + ":" +
           std::to_string(id.indexElt) + ":" +
           std::to_string(id.indexElt2);
}

std::string SoundfontTreePanel::makeStereoGroupKey(const EltID &idA, const EltID &idB)
{
    if (idA.typeElement == elementInstSmpl)
    {
        const int lo = std::min(idA.indexElt2, idB.indexElt2);
        const int hi = std::max(idA.indexElt2, idB.indexElt2);
        return "stereo:zone:" + std::to_string(idA.indexSf2) + ":" +
               std::to_string(idA.indexElt) + ":" +
               std::to_string(lo) + ":" + std::to_string(hi);
    }
    const int lo = std::min(idA.indexElt, idB.indexElt);
    const int hi = std::max(idA.indexElt, idB.indexElt);
    return "stereo:smpl:" + std::to_string(idA.indexSf2) + ":" +
           std::to_string(lo) + ":" + std::to_string(hi);
}

std::string SoundfontTreePanel::keyForItem(const wxTreeItemId &item) const
{
    if (_tree == nullptr || !item.IsOk())
        return {};
    auto * data = dynamic_cast<TreeItemPayload *>(_tree->GetItemData(item));
    if (data == nullptr)
        return {};
    if (data->isStereoGroup)
        return makeStereoGroupKey(data->id, data->partnerId);
    return makeKey(data->id);
}

bool SoundfontTreePanel::isStereoGroupItem(const wxTreeItemId &item) const
{
    if (_tree == nullptr || !item.IsOk())
        return false;
    auto * data = dynamic_cast<TreeItemPayload *>(_tree->GetItemData(item));
    return data != nullptr && data->isStereoGroup;
}

bool SoundfontTreePanel::isMarkableItem(const wxTreeItemId &item) const
{
    if (_tree == nullptr || !item.IsOk())
        return false;
    auto * data = dynamic_cast<TreeItemPayload *>(_tree->GetItemData(item));
    if (data == nullptr)
        return false;
    return data->isStereoGroup || isMarkableType(data->id.typeElement);
}

bool SoundfontTreePanel::isMarkableType(ElementType type)
{
    return type == elementSmpl || type == elementInst ||
           type == elementInstSmpl || type == elementPrst ||
           type == elementPrstInst;
}

wxString SoundfontTreePanel::shortElementName(const wxTreeItemId &item) const
{
    if (_tree == nullptr || !item.IsOk())
        return {};
    auto * data = dynamic_cast<TreeItemPayload *>(_tree->GetItemData(item));
    if (data == nullptr)
        return {};
    if (data->isStereoGroup && _sm != nullptr)
    {
        Soundfont * sf = _sm->getSoundfonts()->getSoundfont(_sf2Index);
        if (sf != nullptr && data->id.typeElement == elementSmpl)
        {
            Smpl * sL = sf->getSample(data->id.indexElt);
            Smpl * sR = sf->getSample(data->partnerId.indexElt);
            if (sL != nullptr && sR != nullptr)
            {
                const std::string baseName = SampleUtils::deriveStereoBaseName(sL->display(), sR->display());
                return A11y::toWx(baseName.empty() ? sL->display() : baseName);
            }
        }
        else if (sf != nullptr && data->id.typeElement == elementInstSmpl)
        {
            InstPrst * inst = sf->getInstrument(data->id.indexElt);
            Division * divL = inst ? inst->getDivision(data->id.indexElt2) : nullptr;
            Division * divR = inst ? inst->getDivision(data->partnerId.indexElt2) : nullptr;
            Smpl * sL = (divL && divL->isSet(champ_sampleID)) ? sf->getSample(divL->getGen(champ_sampleID).wValue) : nullptr;
            Smpl * sR = (divR && divR->isSet(champ_sampleID)) ? sf->getSample(divR->getGen(champ_sampleID).wValue) : nullptr;
            if (sL != nullptr && sR != nullptr)
            {
                const std::string baseName = SampleUtils::deriveStereoBaseName(sL->display(), sR->display());
                return A11y::toWx(baseName.empty() ? sL->display() : baseName) + " stereo zone";
            }
        }
    }
    return shortElementName(data->id);
}

wxString SoundfontTreePanel::shortElementName(const EltID &id) const
{
    if (_sm == nullptr)
        return {};
    Soundfont * sf = _sm->getSoundfonts()->getSoundfont(_sf2Index);
    if (sf == nullptr)
        return {};

    switch (id.typeElement)
    {
    case elementSmpl:
        if (Smpl * s = sf->getSample(id.indexElt))
            return A11y::toWx(s->display());
        return "Sample";
    case elementInst:
        if (InstPrst * i = sf->getInstrument(id.indexElt))
            return A11y::toWx(i->display());
        return "Instrument";
    case elementPrst:
        if (InstPrst * p = sf->getPreset(id.indexElt))
            return A11y::toWx(p->getName());
        return "Preset";
    case elementInstSmpl:
    {
        InstPrst * inst = sf->getInstrument(id.indexElt);
        Division * div = inst ? inst->getDivision(id.indexElt2) : nullptr;
        if (div != nullptr && div->isSet(champ_sampleID))
        {
            if (Smpl * s = sf->getSample(div->getGen(champ_sampleID).wValue))
                return A11y::toWx(s->display()) + " zone";
        }
        return "Zone";
    }
    case elementPrstInst:
    {
        InstPrst * prst = sf->getPreset(id.indexElt);
        Division * div = prst ? prst->getDivision(id.indexElt2) : nullptr;
        if (div != nullptr && div->isSet(champ_instrument))
        {
            if (InstPrst * i = sf->getInstrument(div->getGen(champ_instrument).wValue))
                return A11y::toWx(i->display()) + " layer";
        }
        return "Layer";
    }
    default:
        return describeElement(id);
    }
}

wxString SoundfontTreePanel::describeElement(const EltID &id) const
{
    if (_sm == nullptr)
        return {};
    Soundfont * sf = _sm->getSoundfonts()->getSoundfont(_sf2Index);
    if (sf == nullptr)
        return {};

    auto * knm = KeyNameManager::getInstance();
    wxString base;

    switch (id.typeElement)
    {
    case elementSf2:
    {
        std::string name = sf->_INAM.empty() ? "Untitled SoundFont" : sf->_INAM;
        const int sCount = sf->getSamples().positionCount();
        const int iCount = sf->getInstruments().positionCount();
        const int pCount = sf->getPresets().positionCount();
        base = wxString::Format("SoundFont: %s (%d %s, %d %s, %d %s)",
                                A11y::toWx(name),
                                sCount, sCount == 1 ? "sample" : "samples",
                                iCount, iCount == 1 ? "instrument" : "instruments",
                                pCount, pCount == 1 ? "preset" : "presets");
        break;
    }
    case elementRootSmpl:
        base = wxString::Format("Samples (%d)", sf->getSamples().positionCount());
        break;
    case elementRootInst:
        base = wxString::Format("Instruments (%d)", sf->getInstruments().positionCount());
        break;
    case elementRootPrst:
        base = wxString::Format("Presets (%d)", sf->getPresets().positionCount());
        break;
    case elementSmpl:
    {
        Smpl * smpl = sf->getSample(id.indexElt);
        if (smpl == nullptr)
        {
            base = "Sample";
            break;
        }
        std::string chType = "Mono";
        if (smpl->_sfSampleType == leftSample || smpl->_sfSampleType == RomLeftSample)
            chType = "Left";
        else if (smpl->_sfSampleType == rightSample || smpl->_sfSampleType == RomRightSample)
            chType = "Right";
        else if (smpl->_sfSampleType == linkedSample || smpl->_sfSampleType == RomLinkedSample)
            chType = "Linked";

        const uint32_t rate = smpl->_sound.getUInt32(champ_dwSampleRate);
        const uint32_t rootKey = smpl->_sound.getUInt32(champ_byOriginalPitch);
        const uint32_t loopStart = smpl->_sound.getUInt32(champ_dwStartLoop);
        const uint32_t loopEnd = smpl->_sound.getUInt32(champ_dwEndLoop);
        const std::string loopTxt = (loopEnd > loopStart)
            ? ("Loop " + std::to_string(loopStart) + "-" + std::to_string(loopEnd))
            : "Unlooped";

        base = wxString::Format("%s (Sample, %s, %u Hz, Root %s, %s)",
                                A11y::toWx(smpl->display()),
                                A11y::toWx(chType),
                                rate,
                                A11y::toWx(knm->getKeyName(rootKey)),
                                A11y::toWx(loopTxt));
        break;
    }
    case elementInst:
    {
        InstPrst * inst = sf->getInstrument(id.indexElt);
        if (inst == nullptr)
        {
            base = "Instrument";
            break;
        }
        const int zones = inst->getDivisions().positionCount();
        base = wxString::Format("%s (Instrument, %d %s)",
                                A11y::toWx(inst->display()),
                                zones, zones == 1 ? "zone" : "zones");
        break;
    }
    case elementInstSmpl:
    {
        InstPrst * inst = sf->getInstrument(id.indexElt);
        Division * div = inst ? inst->getDivision(id.indexElt2) : nullptr;
        if (div == nullptr)
        {
            base = "Zone";
            break;
        }
        std::string smplName = "Unknown";
        std::string chRole;
        if (div->isSet(champ_sampleID))
        {
            if (Smpl * s = sf->getSample(div->getGen(champ_sampleID).wValue))
            {
                smplName = s->display();
                if (s->_sfSampleType == leftSample || s->_sfSampleType == RomLeftSample)
                    chRole = "Left, ";
                else if (s->_sfSampleType == rightSample || s->_sfSampleType == RomRightSample)
                    chRole = "Right, ";
                else if (s->_sfSampleType == linkedSample || s->_sfSampleType == RomLinkedSample)
                    chRole = "Linked, ";
            }
        }
        RangesType kr{0, 127};
        if (div->isSet(champ_keyRange))
            kr = div->getGen(champ_keyRange).rValue;
        else if (inst->getGlobalDivision()->isSet(champ_keyRange))
            kr = inst->getGlobalDivision()->getGen(champ_keyRange).rValue;
        RangesType vr{0, 127};
        if (div->isSet(champ_velRange))
            vr = div->getGen(champ_velRange).rValue;
        else if (inst->getGlobalDivision()->isSet(champ_velRange))
            vr = inst->getGlobalDivision()->getGen(champ_velRange).rValue;

        base = wxString::Format("%s (Zone, %sKeys %s-%s, Vel %u-%u)",
                                A11y::toWx(smplName),
                                A11y::toWx(chRole),
                                A11y::toWx(knm->getKeyName(kr.byLo)),
                                A11y::toWx(knm->getKeyName(kr.byHi)),
                                vr.byLo, vr.byHi);
        break;
    }
    case elementPrst:
    {
        InstPrst * prst = sf->getPreset(id.indexElt);
        if (prst == nullptr)
        {
            base = "Preset";
            break;
        }
        const int layers = prst->getDivisions().positionCount();
        base = wxString::Format("%s (%03d:%03d Preset, %d %s)",
                                A11y::toWx(prst->getName()),
                                prst->getExtraField(champ_wBank),
                                prst->getExtraField(champ_wPreset),
                                layers, layers == 1 ? "layer" : "layers");
        break;
    }
    case elementPrstInst:
    {
        InstPrst * prst = sf->getPreset(id.indexElt);
        Division * div = prst ? prst->getDivision(id.indexElt2) : nullptr;
        if (div == nullptr)
        {
            base = "Layer";
            break;
        }
        std::string instName = "Unknown";
        if (div->isSet(champ_instrument))
        {
            if (InstPrst * i = sf->getInstrument(div->getGen(champ_instrument).wValue))
                instName = i->display();
        }
        RangesType kr{0, 127};
        if (div->isSet(champ_keyRange))
            kr = div->getGen(champ_keyRange).rValue;
        else if (prst->getGlobalDivision()->isSet(champ_keyRange))
            kr = prst->getGlobalDivision()->getGen(champ_keyRange).rValue;
        base = wxString::Format("%s (Layer, Keys %s-%s)",
                                A11y::toWx(instName),
                                A11y::toWx(knm->getKeyName(kr.byLo)),
                                A11y::toWx(knm->getKeyName(kr.byHi)));
        break;
    }
    default:
        base = A11y::toWx(id.toString());
        break;
    }

    if (isMarkableType(id.typeElement) && _markedKeys.count(makeKey(id)) > 0)
        base += ", [Selected]";
    return base;
}

wxString SoundfontTreePanel::describeStereoGroup(const EltID &leftId, const EltID &rightId) const
{
    if (_sm == nullptr)
        return "Stereo Group";
    Soundfont * sf = _sm->getSoundfonts()->getSoundfont(_sf2Index);
    if (sf == nullptr)
        return "Stereo Group";

    auto * knm = KeyNameManager::getInstance();

    if (leftId.typeElement == elementInstSmpl)
    {
        InstPrst * inst = sf->getInstrument(leftId.indexElt);
        Division * divL = inst ? inst->getDivision(leftId.indexElt2) : nullptr;
        Division * divR = inst ? inst->getDivision(rightId.indexElt2) : nullptr;
        if (inst == nullptr || divL == nullptr || divR == nullptr)
            return "Stereo Zone";

        Smpl * sL = divL->isSet(champ_sampleID) ? sf->getSample(divL->getGen(champ_sampleID).wValue) : nullptr;
        Smpl * sR = divR->isSet(champ_sampleID) ? sf->getSample(divR->getGen(champ_sampleID).wValue) : nullptr;
        std::string baseName = (sL && sR) ? SampleUtils::deriveStereoBaseName(sL->display(), sR->display()) : "";
        if (baseName.empty())
            baseName = sL ? sL->display() : "Stereo Zone";

        auto effectiveDivRange = [inst](Division * div, AttributeType champ) -> RangesType {
            if (div->isSet(champ))
                return div->getGen(champ).rValue;
            if (inst->getGlobalDivision()->isSet(champ))
                return inst->getGlobalDivision()->getGen(champ).rValue;
            return RangesType{0, 127};
        };

        const RangesType krL = effectiveDivRange(divL, champ_keyRange);
        const RangesType krR = effectiveDivRange(divR, champ_keyRange);
        const std::string keysTxt = (krL.byLo == krR.byLo && krL.byHi == krR.byHi)
            ? ("Keys " + knm->getKeyName(krL.byLo) + "-" + knm->getKeyName(krL.byHi))
            : ("Keys Mixed (L " + knm->getKeyName(krL.byLo) + "-" + knm->getKeyName(krL.byHi) +
               ", R " + knm->getKeyName(krR.byLo) + "-" + knm->getKeyName(krR.byHi) + ")");

        const RangesType vrL = effectiveDivRange(divL, champ_velRange);
        const RangesType vrR = effectiveDivRange(divR, champ_velRange);
        const std::string velTxt = (vrL.byLo == vrR.byLo && vrL.byHi == vrR.byHi)
            ? ("Vel " + std::to_string(vrL.byLo) + "-" + std::to_string(vrL.byHi))
            : ("Vel Mixed (L " + std::to_string(vrL.byLo) + "-" + std::to_string(vrL.byHi) +
               ", R " + std::to_string(vrR.byLo) + "-" + std::to_string(vrR.byHi) + ")");

        wxString label = wxString::Format("%s (Stereo Zone, %s, %s)",
                                          A11y::toWx(baseName),
                                          A11y::toWx(keysTxt),
                                          A11y::toWx(velTxt));
        if (_markedKeys.count(makeStereoGroupKey(leftId, rightId)) > 0)
            label += ", [Selected]";
        return label;
    }

    Smpl * sL = sf->getSample(leftId.indexElt);
    Smpl * sR = sf->getSample(rightId.indexElt);
    if (sL == nullptr || sR == nullptr)
        return "Stereo Group";

    std::string baseName = SampleUtils::deriveStereoBaseName(sL->display(), sR->display());
    if (baseName.empty())
        baseName = sL->display();

    const uint32_t rateL = sL->_sound.getUInt32(champ_dwSampleRate);
    const uint32_t rateR = sR->_sound.getUInt32(champ_dwSampleRate);
    const std::string rateTxt = (rateL == rateR)
        ? (std::to_string(rateL) + " Hz")
        : (std::to_string(rateL) + "/" + std::to_string(rateR) + " Hz");

    const uint32_t rootL = sL->_sound.getUInt32(champ_byOriginalPitch);
    const uint32_t rootR = sR->_sound.getUInt32(champ_byOriginalPitch);
    const std::string rootTxt = (rootL == rootR)
        ? ("Root " + knm->getKeyName(rootL))
        : ("Root " + knm->getKeyName(rootL) + "/" + knm->getKeyName(rootR));

    const uint32_t startL = sL->_sound.getUInt32(champ_dwStartLoop);
    const uint32_t endL = sL->_sound.getUInt32(champ_dwEndLoop);
    const uint32_t startR = sR->_sound.getUInt32(champ_dwStartLoop);
    const uint32_t endR = sR->_sound.getUInt32(champ_dwEndLoop);
    std::string loopTxt;
    if (startL != startR || endL != endR)
        loopTxt = "Loop Mixed";
    else if (endL > startL)
        loopTxt = "Loop " + std::to_string(startL) + "-" + std::to_string(endL);
    else
        loopTxt = "Unlooped";

    wxString label = wxString::Format("%s (Stereo Group, %s, %s, %s)",
                                      A11y::toWx(baseName),
                                      A11y::toWx(rateTxt),
                                      A11y::toWx(rootTxt),
                                      A11y::toWx(loopTxt));
    if (_markedKeys.count(makeStereoGroupKey(leftId, rightId)) > 0)
        label += ", [Selected]";
    return label;
}

void SoundfontTreePanel::updateItemPresentation(const wxTreeItemId &item)
{
    if (_tree == nullptr || !item.IsOk())
        return;
    auto * data = dynamic_cast<TreeItemPayload *>(_tree->GetItemData(item));
    if (data == nullptr)
        return;
    const std::string key = keyForItem(item);
    if (data->isStereoGroup)
        _tree->SetItemText(item, describeStereoGroup(data->id, data->partnerId));
    else
        _tree->SetItemText(item, describeElement(data->id));
    _tree->SetItemBold(item, isMarkableItem(item) && _markedKeys.count(key) > 0);
}

void SoundfontTreePanel::refreshSubtreePresentation(const wxTreeItemId &node)
{
    if (_tree == nullptr || !node.IsOk())
        return;
    updateItemPresentation(node);
    wxTreeItemIdValue cookie;
    for (wxTreeItemId child = _tree->GetFirstChild(node, cookie);
         child.IsOk();
         child = _tree->GetNextChild(node, cookie))
    {
        refreshSubtreePresentation(child);
    }
}

void SoundfontTreePanel::toggleMarkCurrent()
{
    if (_tree == nullptr)
        return;
    const wxTreeItemId cur = _tree->GetSelection();
    if (!cur.IsOk())
        return;
    if (!isMarkableItem(cur))
    {
        if (_onAnnounce)
            _onAnnounce("Only Samples, Instruments, Presets, or Zones can be selected.");
        return;
    }

    const std::string key = keyForItem(cur);
    const bool nowMarked = (_markedKeys.count(key) == 0);
    if (nowMarked)
        _markedKeys.insert(key);
    else
        _markedKeys.erase(key);

    _anchorKey = key;
    _inRangeSelect = false;
    updateItemPresentation(cur);

    if (_onAnnounce)
    {
        _onAnnounce(wxString::Format("%s %s (%zu selected).",
                                     shortElementName(cur),
                                     nowMarked ? "selected" : "unselected",
                                     visibleMarkedCount()));
    }
}

void SoundfontTreePanel::rangeSelectStep(bool moveDown)
{
    if (_tree == nullptr)
        return;
    const wxTreeItemId cur = _tree->GetSelection();
    if (!cur.IsOk())
        return;

    const wxTreeItemId next = moveDown ? _tree->GetNextSibling(cur) : _tree->GetPrevSibling(cur);
    if (!next.IsOk())
        return;

    if (!isMarkableItem(cur) || !isMarkableItem(next))
    {
        _tree->SelectItem(next);
        _tree->EnsureVisible(next);
        return;
    }

    const wxTreeItemId parent = _tree->GetItemParent(cur);
    auto anchorIt = _itemMap.find(_anchorKey);
    if (!_inRangeSelect || anchorIt == _itemMap.end() || !anchorIt->second.IsOk() ||
        _tree->GetItemParent(anchorIt->second) != parent)
    {
        _anchorKey = keyForItem(cur);
        _rangePreKeys = _markedKeys;
        _inRangeSelect = true;
    }

    // Collect siblings in order and mark the inclusive range [anchor .. next] while preserving pre-range marks.
    std::vector<wxTreeItemId> siblings;
    wxTreeItemIdValue cookie;
    for (wxTreeItemId child = _tree->GetFirstChild(parent, cookie);
         child.IsOk();
         child = _tree->GetNextChild(parent, cookie))
    {
        siblings.push_back(child);
    }

    int anchorIdx = -1;
    int nextIdx = -1;
    const std::string nextKey = keyForItem(next);
    for (int i = 0; i < static_cast<int>(siblings.size()); ++i)
    {
        const std::string k = keyForItem(siblings[static_cast<size_t>(i)]);
        if (k == _anchorKey)
            anchorIdx = i;
        if (k == nextKey)
            nextIdx = i;
    }

    if (anchorIdx >= 0 && nextIdx >= 0)
    {
        const int lo = std::min(anchorIdx, nextIdx);
        const int hi = std::max(anchorIdx, nextIdx);
        for (int i = 0; i < static_cast<int>(siblings.size()); ++i)
        {
            const wxTreeItemId &sib = siblings[static_cast<size_t>(i)];
            if (!isMarkableItem(sib))
                continue;
            const std::string sibKey = keyForItem(sib);
            const bool shouldMark = (i >= lo && i <= hi) || (_rangePreKeys.count(sibKey) > 0);
            const bool isMarked = (_markedKeys.count(sibKey) > 0);
            if (shouldMark != isMarked)
            {
                if (shouldMark)
                    _markedKeys.insert(sibKey);
                else
                    _markedKeys.erase(sibKey);
                updateItemPresentation(sib);
            }
        }
    }

    _settingSelectionFromRange = true;
    _tree->SelectItem(next);
    _settingSelectionFromRange = false;
    _tree->EnsureVisible(next);

    if (_onAnnounce)
    {
        _onAnnounce(wxString::Format("%s, range %zu selected.",
                                     shortElementName(next),
                                     visibleMarkedCount()));
    }
}

void SoundfontTreePanel::selectAllInCurrentGroup()
{
    if (_tree == nullptr)
        return;
    const wxTreeItemId cur = _tree->GetSelection();
    if (!cur.IsOk())
        return;

    const EltID curId = elementIdForItem(cur);
    wxTreeItemId parent;
    if (curId.typeElement == elementRootSmpl || curId.typeElement == elementRootInst ||
        curId.typeElement == elementRootPrst)
    {
        parent = cur;
        _tree->Expand(parent);
    }
    else if (isMarkableItem(cur))
    {
        parent = _tree->GetItemParent(cur);
    }
    else
    {
        if (_onAnnounce)
            _onAnnounce("Move to Samples, Instruments, Presets, or an item inside them to select all.");
        return;
    }

    size_t groupMarked = 0;
    wxTreeItemIdValue cookie;
    for (wxTreeItemId child = _tree->GetFirstChild(parent, cookie);
         child.IsOk();
         child = _tree->GetNextChild(parent, cookie))
    {
        if (!isMarkableItem(child))
            continue;
        _markedKeys.insert(keyForItem(child));
        updateItemPresentation(child);
        ++groupMarked;
    }

    _inRangeSelect = false;
    if (_onAnnounce)
    {
        if (groupMarked == 0)
            _onAnnounce("No items in this group to select.");
        else
            _onAnnounce(wxString::Format("Selected all %zu %s (%zu total selected).",
                                         groupMarked,
                                         groupMarked == 1 ? "item" : "items",
                                         visibleMarkedCount()));
    }
}

void SoundfontTreePanel::clearMarkedSelection(bool announceCleared)
{
    if (_markedKeys.empty())
        return;
    const std::set<std::string> oldKeys = std::move(_markedKeys);
    _markedKeys.clear();
    _rangePreKeys.clear();
    _inRangeSelect = false;
    _anchorKey.clear();

    for (const std::string &key : oldKeys)
    {
        auto it = _itemMap.find(key);
        if (it != _itemMap.end() && it->second.IsOk())
            updateItemPresentation(it->second);
    }

    if (announceCleared && _onAnnounce)
        _onAnnounce("Cleared selection.");
}

void SoundfontTreePanel::unmarkIds(const IdList &ids)
{
    if (_markedKeys.empty() || ids.empty())
        return;
    for (const EltID &id : ids)
    {
        const std::string key = makeKey(id);
        if (_markedKeys.erase(key) > 0)
        {
            _rangePreKeys.erase(key);
            auto it = _itemMap.find(key);
            if (it != _itemMap.end() && it->second.IsOk())
                updateItemPresentation(it->second);
        }
        auto gIt = _groupMapByMemberKey.find(key);
        if (gIt != _groupMapByMemberKey.end() && gIt->second.IsOk())
        {
            const std::string gKey = keyForItem(gIt->second);
            if (_markedKeys.erase(gKey) > 0)
            {
                _rangePreKeys.erase(gKey);
                updateItemPresentation(gIt->second);
            }
        }
    }
    _inRangeSelect = false;
}

size_t SoundfontTreePanel::visibleMarkedCount() const
{
    size_t count = 0;
    for (const std::string &key : _markedKeys)
    {
        auto it = _itemMap.find(key);
        if (it != _itemMap.end() && it->second.IsOk())
            ++count;
    }
    return count;
}

void SoundfontTreePanel::collectMarkedInSubtree(const wxTreeItemId &node, IdList &out) const
{
    if (_tree == nullptr || !node.IsOk())
        return;
    auto * data = dynamic_cast<TreeItemPayload *>(_tree->GetItemData(node));
    if (data != nullptr && isMarkableItem(node) && _markedKeys.count(keyForItem(node)) > 0)
    {
        EltID copy = data->id;
        if ((_sm == nullptr || _sm->isValid(copy)) && !out.contains(data->id))
            out.push_back(data->id);
        if (data->isStereoGroup && data->partnerId.typeElement != elementUnknown)
        {
            EltID partnerCopy = data->partnerId;
            if ((_sm == nullptr || _sm->isValid(partnerCopy)) && !out.contains(data->partnerId))
                out.push_back(data->partnerId);
        }
    }

    wxTreeItemIdValue cookie;
    for (wxTreeItemId child = _tree->GetFirstChild(node, cookie);
         child.IsOk();
         child = _tree->GetNextChild(node, cookie))
    {
        collectMarkedInSubtree(child, out);
    }
}

IdList SoundfontTreePanel::selectedIds() const
{
    IdList result;
    if (_tree != nullptr && !_markedKeys.empty())
    {
        const wxTreeItemId root = _tree->GetRootItem();
        if (root.IsOk())
            collectMarkedInSubtree(root, result);
        if (!result.empty())
            return result;
    }
    if (_tree != nullptr)
    {
        const wxTreeItemId cur = _tree->GetSelection();
        if (cur.IsOk())
        {
            auto * data = dynamic_cast<TreeItemPayload *>(_tree->GetItemData(cur));
            if (data != nullptr && data->id.typeElement != elementUnknown)
            {
                result.push_back(data->id);
                if (data->isStereoGroup && data->partnerId.typeElement != elementUnknown)
                    result.push_back(data->partnerId);
                return result;
            }
        }
    }
    const EltID single = selectedId();
    if (single.typeElement != elementUnknown)
        result.push_back(single);
    return result;
}

void SoundfontTreePanel::rebuildTree(const EltID &preferSelectId, bool preferStereoGroup)
{
    if (_sm == nullptr || _tree == nullptr)
        return;

    const wxTreeItemId prevSel = _tree->GetSelection();
    const bool prevWasGroup = prevSel.IsOk() && isStereoGroupItem(prevSel);
    const bool wantStereoGroup = preferStereoGroup || (prevWasGroup && preferSelectId == selectedId());

    ++_rebuildGeneration;
    _rebuildPending = false;
    _pendingPairCheckInsts.clear();
    _pairVerifyPending = false;
    _pendingRestoreId = EltID(elementUnknown);
    _pendingRestoreGroup = false;

    Soundfont * sf = _sm->getSoundfonts()->getSoundfont(_sf2Index);
    if (sf == nullptr)
        return;

    const std::string filter = Utils::toLowerAscii(Utils::trim(A11y::toUtf8(_filterBox->GetValue())));
    auto matchesFilter = [&filter](const wxString &txt) {
        if (filter.empty())
            return true;
        return Utils::toLowerAscii(A11y::toUtf8(txt)).find(filter) != std::string::npos;
    };

    // Snapshot all currently expanded nodes before clearing
    std::set<std::string> nextExpanded = _expandedKeys;
    for (const auto &kv : _itemMap)
    {
        if (kv.second.IsOk() && _tree->IsExpanded(kv.second))
            nextExpanded.insert(kv.first);
        else if (kv.second.IsOk())
            nextExpanded.erase(kv.first);
    }
    _expandedKeys.swap(nextExpanded);

    _ignoreSelectionEvents = true;
    _tree->Freeze();
    _tree->DeleteAllItems();
    _itemMap.clear();
    _groupMapByMemberKey.clear();

    auto appendStereoGroupNode = [&](const wxTreeItemId &parentNode,
                                     const EltID &leftId,
                                     const EltID &rightId,
                                     bool parentAlreadyMatched) -> bool {
        const wxString groupLabel = describeStereoGroup(leftId, rightId);
        const wxString leftLabel = describeElement(leftId);
        const wxString rightLabel = describeElement(rightId);

        const bool groupMatches = matchesFilter(groupLabel);
        const bool leftMatches = matchesFilter(leftLabel);
        const bool rightMatches = matchesFilter(rightLabel);
        if (!filter.empty() && !parentAlreadyMatched && !groupMatches && !leftMatches && !rightMatches)
            return false;

        const std::string groupKey = makeStereoGroupKey(leftId, rightId);
        wxTreeItemId groupNode = _tree->AppendItem(parentNode, groupLabel, -1, -1,
                                                   new TreeItemPayload(leftId, rightId, true));
        if (_markedKeys.count(groupKey) > 0)
            _tree->SetItemBold(groupNode, true);
        _itemMap[groupKey] = groupNode;
        _groupMapByMemberKey[makeKey(leftId)] = groupNode;
        _groupMapByMemberKey[makeKey(rightId)] = groupNode;

        if (filter.empty() || parentAlreadyMatched || groupMatches || leftMatches)
        {
            wxTreeItemId leftNode = _tree->AppendItem(groupNode, leftLabel, -1, -1,
                                                      new TreeItemPayload(leftId));
            if (_markedKeys.count(makeKey(leftId)) > 0)
                _tree->SetItemBold(leftNode, true);
            _itemMap[makeKey(leftId)] = leftNode;
        }
        if (filter.empty() || parentAlreadyMatched || groupMatches || rightMatches)
        {
            wxTreeItemId rightNode = _tree->AppendItem(groupNode, rightLabel, -1, -1,
                                                       new TreeItemPayload(rightId));
            if (_markedKeys.count(makeKey(rightId)) > 0)
                _tree->SetItemBold(rightNode, true);
            _itemMap[makeKey(rightId)] = rightNode;
        }

        if ((!filter.empty() && (leftMatches || rightMatches) && !groupMatches && !parentAlreadyMatched) ||
            _expandedKeys.count(groupKey) > 0)
        {
            _tree->Expand(groupNode);
        }
        return true;
    };

    const EltID rootId(elementSf2, _sf2Index);
    wxTreeItemId rootItem = _tree->AddRoot(describeElement(rootId), -1, -1, new TreeItemPayload(rootId));
    _itemMap[makeKey(rootId)] = rootItem;

    // Samples category (grouping mutual stereo pairs under a collapsible parent node)
    const EltID smplRootId(elementRootSmpl, _sf2Index);
    wxTreeItemId smplRoot = _tree->AppendItem(rootItem, describeElement(smplRootId), -1, -1,
                                              new TreeItemPayload(smplRootId));
    _itemMap[makeKey(smplRootId)] = smplRoot;
    const auto &samples = sf->getSamples();
    std::set<int> visitedSamples;
    for (int pos = 0; pos < samples.positionCount(); ++pos)
    {
        Smpl * s = samples.atPosition(pos);
        if (s == nullptr || s->isHidden())
            continue;
        const int idx = s->getId().indexElt;
        if (visitedSamples.count(idx) > 0)
            continue;

        int leftIdx = -1, rightIdx = -1;
        if (SoundfontBinder::resolveMutualStereoSamplePair(sf, idx, leftIdx, rightIdx))
        {
            visitedSamples.insert(leftIdx);
            visitedSamples.insert(rightIdx);

            const EltID leftId(elementSmpl, _sf2Index, leftIdx);
            const EltID rightId(elementSmpl, _sf2Index, rightIdx);
            appendStereoGroupNode(smplRoot, leftId, rightId, false);
            continue;
        }

        visitedSamples.insert(idx);
        EltID id = s->getId();
        wxString label = describeElement(id);
        if (!matchesFilter(label))
            continue;
        wxTreeItemId node = _tree->AppendItem(smplRoot, label, -1, -1, new TreeItemPayload(id));
        if (_markedKeys.count(makeKey(id)) > 0)
            _tree->SetItemBold(node, true);
        _itemMap[makeKey(id)] = node;
    }

    // Instruments category (grouping paired stereo L/R zones under a collapsible Stereo Zone node)
    {
        const EltID instCatId(elementRootInst, _sf2Index);
        wxTreeItemId catRoot = _tree->AppendItem(rootItem, describeElement(instCatId), -1, -1,
                                                 new TreeItemPayload(instCatId));
        _itemMap[makeKey(instCatId)] = catRoot;
        const auto &insts = sf->getInstruments();
        for (int pos = 0; pos < insts.positionCount(); ++pos)
        {
            InstPrst * parentElt = insts.atPosition(pos);
            if (parentElt == nullptr || parentElt->isHidden())
                continue;
            const EltID parentEltId = parentElt->getId();
            const wxString parentLabel = describeElement(parentEltId);
            const bool parentMatches = matchesFilter(parentLabel);

            const std::vector<StereoZoneEntry> zoneEntries =
                SoundfontBinder::groupInstrumentZones(sf, _sf2Index, parentEltId.indexElt);

            std::vector<StereoZoneEntry> visibleEntries;
            for (const StereoZoneEntry &entry : zoneEntries)
            {
                if (entry.isStereoPair)
                {
                    if (filter.empty() || parentMatches ||
                        matchesFilter(describeStereoGroup(entry.primaryZoneId, entry.partnerZoneId)) ||
                        matchesFilter(describeElement(entry.primaryZoneId)) ||
                        matchesFilter(describeElement(entry.partnerZoneId)))
                    {
                        visibleEntries.push_back(entry);
                    }
                }
                else
                {
                    if (filter.empty() || parentMatches || matchesFilter(describeElement(entry.primaryZoneId)))
                        visibleEntries.push_back(entry);
                }
            }

            if (!filter.empty() && !parentMatches && visibleEntries.empty())
                continue;

            const std::string parentKey = makeKey(parentEltId);
            wxTreeItemId parentNode = _tree->AppendItem(catRoot, parentLabel, -1, -1, new TreeItemPayload(parentEltId));
            if (_markedKeys.count(parentKey) > 0)
                _tree->SetItemBold(parentNode, true);
            _itemMap[parentKey] = parentNode;

            for (const StereoZoneEntry &entry : visibleEntries)
            {
                if (entry.isStereoPair)
                {
                    appendStereoGroupNode(parentNode, entry.primaryZoneId, entry.partnerZoneId, parentMatches);
                }
                else
                {
                    const wxString divLabel = describeElement(entry.primaryZoneId);
                    wxTreeItemId divNode = _tree->AppendItem(parentNode, divLabel, -1, -1,
                                                             new TreeItemPayload(entry.primaryZoneId));
                    if (_markedKeys.count(makeKey(entry.primaryZoneId)) > 0)
                        _tree->SetItemBold(divNode, true);
                    _itemMap[makeKey(entry.primaryZoneId)] = divNode;
                }
            }
            if (!filter.empty() || _expandedKeys.count(parentKey) > 0)
                _tree->Expand(parentNode);
        }
        if (!filter.empty() || _expandedKeys.count(makeKey(instCatId)) > 0)
            _tree->Expand(catRoot);
    }

    // Presets category (flat layers referencing Instruments)
    {
        const EltID prstCatId(elementRootPrst, _sf2Index);
        wxTreeItemId catRoot = _tree->AppendItem(rootItem, describeElement(prstCatId), -1, -1,
                                                 new TreeItemPayload(prstCatId));
        _itemMap[makeKey(prstCatId)] = catRoot;
        const auto &prsts = sf->getPresets();
        for (int pos = 0; pos < prsts.positionCount(); ++pos)
        {
            InstPrst * parentElt = prsts.atPosition(pos);
            if (parentElt == nullptr || parentElt->isHidden())
                continue;
            EltID parentEltId = parentElt->getId();
            wxString parentLabel = describeElement(parentEltId);

            std::vector<std::pair<EltID, wxString>> matchingDivs;
            const auto &divs = parentElt->getDivisions();
            for (int d = 0; d < divs.positionCount(); ++d)
            {
                Division * div = divs.atPosition(d);
                if (div == nullptr || div->isHidden())
                    continue;
                EltID divId = div->getId();
                wxString divLabel = describeElement(divId);
                if (matchesFilter(parentLabel) || matchesFilter(divLabel))
                    matchingDivs.emplace_back(divId, divLabel);
            }

            if (!filter.empty() && !matchesFilter(parentLabel) && matchingDivs.empty())
                continue;

            const std::string parentKey = makeKey(parentEltId);
            wxTreeItemId parentNode = _tree->AppendItem(catRoot, parentLabel, -1, -1, new TreeItemPayload(parentEltId));
            if (_markedKeys.count(parentKey) > 0)
                _tree->SetItemBold(parentNode, true);
            _itemMap[parentKey] = parentNode;
            for (const auto &p : matchingDivs)
            {
                wxTreeItemId divNode = _tree->AppendItem(parentNode, p.second, -1, -1, new TreeItemPayload(p.first));
                if (_markedKeys.count(makeKey(p.first)) > 0)
                    _tree->SetItemBold(divNode, true);
                _itemMap[makeKey(p.first)] = divNode;
            }
            if (!filter.empty() || _expandedKeys.count(parentKey) > 0)
                _tree->Expand(parentNode);
        }
        if (!filter.empty() || _expandedKeys.count(makeKey(prstCatId)) > 0)
            _tree->Expand(catRoot);
    }

    _tree->Expand(rootItem);
    if (!filter.empty() || _expandedKeys.count(makeKey(smplRootId)) > 0)
        _tree->Expand(smplRoot);

    if (filter.empty())
    {
        for (auto it = _markedKeys.begin(); it != _markedKeys.end(); )
        {
            if (_itemMap.find(*it) == _itemMap.end())
                it = _markedKeys.erase(it);
            else
                ++it;
        }
    }

    wxTreeItemId target = findItemById(preferSelectId, wantStereoGroup);
    if (!target.IsOk())
        target = rootItem;
    _tree->SelectItem(target);
    _tree->EnsureVisible(target);

    _tree->Thaw();
    _ignoreSelectionEvents = false;

    if (_onSelectionChanged)
    {
        auto * data = dynamic_cast<TreeItemPayload *>(_tree->GetItemData(target));
        _onSelectionChanged(data ? data->id : rootId);
    }
}

wxTreeItemId SoundfontTreePanel::findItemById(const EltID &id, bool preferStereoGroup) const
{
    const std::string key = makeKey(id);
    const bool groupCapable = (id.typeElement == elementSmpl || id.typeElement == elementInstSmpl);
    if (preferStereoGroup && groupCapable)
    {
        auto git = _groupMapByMemberKey.find(key);
        if (git != _groupMapByMemberKey.end())
            return git->second;
    }
    auto it = _itemMap.find(key);
    if (it != _itemMap.end())
        return it->second;
    if (groupCapable)
    {
        auto git = _groupMapByMemberKey.find(key);
        if (git != _groupMapByMemberKey.end())
            return git->second;
    }
    return wxTreeItemId();
}

bool SoundfontTreePanel::selectById(const EltID &id, bool preferStereoGroup)
{
    wxTreeItemId item = findItemById(id, preferStereoGroup);
    if (!item.IsOk())
        return false;
    _tree->SelectItem(item);
    _tree->EnsureVisible(item);
    return true;
}

void SoundfontTreePanel::refreshSamplePresentation(const EltID &id)
{
    onElementUpdated(id);
}

bool SoundfontTreePanel::isStereoGroupSelected() const
{
    if (_tree == nullptr)
        return false;
    return isStereoGroupItem(_tree->GetSelection());
}

EltID SoundfontTreePanel::selectedStereoPartner() const
{
    if (_tree == nullptr)
        return EltID(elementUnknown);
    const wxTreeItemId cur = _tree->GetSelection();
    if (!cur.IsOk())
        return EltID(elementUnknown);
    auto * data = dynamic_cast<TreeItemPayload *>(_tree->GetItemData(cur));
    return (data != nullptr && data->isStereoGroup) ? data->partnerId : EltID(elementUnknown);
}

EltID SoundfontTreePanel::selectedId() const
{
    if (_tree == nullptr)
        return EltID(elementUnknown);
    return elementIdForItem(_tree->GetSelection());
}

EltID SoundfontTreePanel::elementIdForItem(const wxTreeItemId &item) const
{
    if (_tree == nullptr || !item.IsOk())
        return EltID(elementUnknown);
    auto * data = dynamic_cast<TreeItemPayload *>(_tree->GetItemData(item));
    return data ? data->id : EltID(elementUnknown);
}

wxTreeItemId SoundfontTreePanel::findNeighborForSelected() const
{
    if (_tree == nullptr)
        return wxTreeItemId();
    return A11y::findNeighborBeforeDelete(_tree, _tree->GetSelection());
}

EltID SoundfontTreePanel::findSurvivingNeighbor(const IdList &excluding, bool * outIsStereoGroup) const
{
    if (outIsStereoGroup != nullptr)
        *outIsStereoGroup = false;
    if (_tree == nullptr)
        return EltID(elementSf2, _sf2Index);

    const wxTreeItemId cur = _tree->GetSelection();
    if (!cur.IsOk())
        return EltID(elementSf2, _sf2Index);

    auto pickIfSurvives = [&](const wxTreeItemId &item, EltID &outId) -> bool {
        if (!item.IsOk())
            return false;
        auto * data = dynamic_cast<TreeItemPayload *>(_tree->GetItemData(item));
        if (data == nullptr || data->id.typeElement == elementUnknown)
            return false;
        if (excluding.contains(data->id))
            return false;
        if (data->isStereoGroup && data->partnerId.typeElement != elementUnknown && excluding.contains(data->partnerId))
            return false;
        outId = data->id;
        if (outIsStereoGroup != nullptr)
            *outIsStereoGroup = data->isStereoGroup;
        return true;
    };

    EltID result(elementUnknown);
    if (pickIfSurvives(cur, result))
        return result;

    for (wxTreeItemId next = _tree->GetNextSibling(cur); next.IsOk(); next = _tree->GetNextSibling(next))
    {
        if (pickIfSurvives(next, result))
            return result;
    }
    for (wxTreeItemId prev = _tree->GetPrevSibling(cur); prev.IsOk(); prev = _tree->GetPrevSibling(prev))
    {
        if (pickIfSurvives(prev, result))
            return result;
    }
    for (wxTreeItemId parent = _tree->GetItemParent(cur); parent.IsOk(); parent = _tree->GetItemParent(parent))
    {
        if (pickIfSurvives(parent, result))
            return result;
    }
    return EltID(elementSf2, _sf2Index);
}

void SoundfontTreePanel::focusTree()
{
    if (_tree != nullptr)
        _tree->SetFocus();
}

void SoundfontTreePanel::scheduleRebuild()
{
    if (_rebuildPending)
        return;
    _rebuildPending = true;
    if (_pendingRestoreId.typeElement == elementUnknown)
    {
        _pendingRestoreId = selectedId();
        _pendingRestoreGroup = isStereoGroupSelected();
    }
    const uint64_t scheduledGen = _rebuildGeneration;
    wxWeakRef<SoundfontTreePanel> weakSelf(this);
    CallAfter([weakSelf, scheduledGen]() {
        if (weakSelf == nullptr)
            return;
        weakSelf->_rebuildPending = false;
        if (scheduledGen != weakSelf->_rebuildGeneration)
        {
            weakSelf->_pendingRestoreId = EltID(elementUnknown);
            weakSelf->_pendingRestoreGroup = false;
            return;
        }
        const EltID targetId = (weakSelf->_pendingRestoreId.typeElement != elementUnknown)
            ? weakSelf->_pendingRestoreId : weakSelf->selectedId();
        const bool targetGroup = (weakSelf->_pendingRestoreId.typeElement != elementUnknown)
            ? weakSelf->_pendingRestoreGroup : weakSelf->isStereoGroupSelected();
        weakSelf->_pendingRestoreId = EltID(elementUnknown);
        weakSelf->_pendingRestoreGroup = false;
        weakSelf->rebuildTree(targetId, targetGroup);
    });
}

void SoundfontTreePanel::schedulePairVerify(int instIdx)
{
    if (instIdx < 0)
        return;
    _pendingPairCheckInsts.insert(instIdx);
    if (_pairVerifyPending)
        return;
    _pairVerifyPending = true;
    const uint64_t scheduledGen = _rebuildGeneration;
    wxWeakRef<SoundfontTreePanel> weakSelf(this);
    CallAfter([weakSelf, scheduledGen]() {
        if (weakSelf == nullptr)
            return;
        weakSelf->_pairVerifyPending = false;
        const std::set<int> instsToCheck = std::move(weakSelf->_pendingPairCheckInsts);
        weakSelf->_pendingPairCheckInsts.clear();

        if (weakSelf->_rebuildPending || scheduledGen != weakSelf->_rebuildGeneration || weakSelf->_sm == nullptr)
            return;

        bool mismatch = false;
        for (int idx : instsToCheck)
        {
            const std::vector<StereoZoneEntry> entries =
                SoundfontBinder::groupInstrumentZones(weakSelf->_sm, weakSelf->_sf2Index, idx);
            for (const StereoZoneEntry &entry : entries)
            {
                const std::string pKey = makeKey(entry.primaryZoneId);
                auto gIt = weakSelf->_groupMapByMemberKey.find(pKey);
                const bool wasInGroup = (gIt != weakSelf->_groupMapByMemberKey.end() && gIt->second.IsOk());
                if (entry.isStereoPair != wasInGroup)
                {
                    mismatch = true;
                    break;
                }
                if (entry.isStereoPair)
                {
                    auto * gData = dynamic_cast<TreeItemPayload *>(weakSelf->_tree->GetItemData(gIt->second));
                    if (gData == nullptr ||
                        std::min(gData->id.indexElt2, gData->partnerId.indexElt2) !=
                            std::min(entry.primaryZoneId.indexElt2, entry.partnerZoneId.indexElt2) ||
                        std::max(gData->id.indexElt2, gData->partnerId.indexElt2) !=
                            std::max(entry.primaryZoneId.indexElt2, entry.partnerZoneId.indexElt2))
                    {
                        mismatch = true;
                        break;
                    }
                }
            }
            if (mismatch)
                break;
        }

        if (mismatch)
            weakSelf->rebuildTree(weakSelf->selectedId(), weakSelf->isStereoGroupSelected());
    });
}

void SoundfontTreePanel::onElementBeingAdded(EltID id)
{
    _pendingRestoreId = id;
    _pendingRestoreGroup = ((id.typeElement == elementSmpl || id.typeElement == elementInstSmpl) && _sm != nullptr);
    scheduleRebuild();
}

void SoundfontTreePanel::onEndOfAddition()
{
    scheduleRebuild();
}

void SoundfontTreePanel::onElementUpdated(EltID id)
{
    if (_tree == nullptr)
    {
        scheduleRebuild();
        return;
    }

    if (id.typeElement == elementSmpl && _sm != nullptr)
    {
        Soundfont * sf = _sm->getSoundfonts()->getSoundfont(_sf2Index);
        int leftIdx = -1, rightIdx = -1;
        const bool isNowMutualPair = SoundfontBinder::resolveMutualStereoSamplePair(sf, id.indexElt, leftIdx, rightIdx);
        auto gIt = _groupMapByMemberKey.find(makeKey(id));
        const bool wasInGroup = (gIt != _groupMapByMemberKey.end() && gIt->second.IsOk());
        if (isNowMutualPair != wasInGroup)
        {
            scheduleRebuild();
            return;
        }
        if (wasInGroup)
        {
            auto * gData = dynamic_cast<TreeItemPayload *>(_tree->GetItemData(gIt->second));
            if (gData == nullptr ||
                std::min(gData->id.indexElt, gData->partnerId.indexElt) != std::min(leftIdx, rightIdx) ||
                std::max(gData->id.indexElt, gData->partnerId.indexElt) != std::max(leftIdx, rightIdx))
            {
                scheduleRebuild();
                return;
            }
            updateItemPresentation(gIt->second);
        }
    }
    else if (id.typeElement == elementInstSmpl && _sm != nullptr)
    {
        auto gIt = _groupMapByMemberKey.find(makeKey(id));
        if (gIt != _groupMapByMemberKey.end() && gIt->second.IsOk())
            updateItemPresentation(gIt->second);
        schedulePairVerify(id.indexElt);
    }

    wxTreeItemId item = findItemById(id, false);
    if (item.IsOk())
    {
        if (id.typeElement == elementInst || id.typeElement == elementPrst)
            refreshSubtreePresentation(item);
        else
            updateItemPresentation(item);
    }
    else
    {
        scheduleRebuild();
    }
}

void SoundfontTreePanel::onElementBeingDeleted(EltID id, bool /*storeExpandedState*/)
{
    const std::string key = makeKey(id);
    _markedKeys.erase(key);
    wxTreeItemId deletedItem = findItemById(id, true);
    if (deletedItem.IsOk())
    {
        if (isStereoGroupItem(deletedItem))
            _markedKeys.erase(keyForItem(deletedItem));
        wxTreeItemId neighbor = A11y::findNeighborBeforeDelete(_tree, deletedItem);
        if (neighbor.IsOk())
        {
            if (auto * data = dynamic_cast<TreeItemPayload *>(_tree->GetItemData(neighbor)))
            {
                _pendingRestoreId = data->id;
                _pendingRestoreGroup = data->isStereoGroup;
            }
        }
    }
    scheduleRebuild();
}

void SoundfontTreePanel::onEndOfDeletion()
{
    scheduleRebuild();
}

void SoundfontTreePanel::onVisibilityChanged(EltID /*id*/)
{
    scheduleRebuild();
}
