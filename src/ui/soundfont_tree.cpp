/***************************************************************************
**  a11y_soundfont - NVDA-accessible SoundFont Tree Panel                 **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#include "soundfont_tree.h"
#include "a11y_helpers.h"
#include "division.h"
#include "instprst.h"
#include "keynamemanager.h"
#include "smpl.h"
#include "soundfont.h"
#include "soundfontmanager.h"
#include "soundfonts.h"
#include "utils.h"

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
        rebuildTree(selectedId());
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
        rebuildTree(selectedId());
        _filterBox->SetFocus();
        if (_onAnnounce)
            _onAnnounce("Tree filter cleared.");
    });
    _tree->Bind(wxEVT_TREE_SEL_CHANGED, [this](wxTreeEvent &ev) {
        if (_ignoreSelectionEvents)
            return;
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
    _tree->Bind(wxEVT_TREE_KEY_DOWN, [this](wxTreeEvent &ev) {
        if (ev.GetKeyCode() == WXK_DELETE && _onRequestDelete)
            _onRequestDelete();
        else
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

wxString SoundfontTreePanel::describeElement(const EltID &id) const
{
    if (_sm == nullptr)
        return {};
    Soundfont * sf = _sm->getSoundfonts()->getSoundfont(_sf2Index);
    if (sf == nullptr)
        return {};

    auto * knm = KeyNameManager::getInstance();

    switch (id.typeElement)
    {
    case elementSf2:
    {
        std::string name = sf->_INAM.empty() ? "Untitled SoundFont" : sf->_INAM;
        const int sCount = sf->getSamples().positionCount();
        const int iCount = sf->getInstruments().positionCount();
        const int pCount = sf->getPresets().positionCount();
        return wxString::Format("SoundFont: %s (%d %s, %d %s, %d %s)",
                                A11y::toWx(name),
                                sCount, sCount == 1 ? "sample" : "samples",
                                iCount, iCount == 1 ? "instrument" : "instruments",
                                pCount, pCount == 1 ? "preset" : "presets");
    }
    case elementRootSmpl:
        return wxString::Format("Samples (%d)", sf->getSamples().positionCount());
    case elementRootInst:
        return wxString::Format("Instruments (%d)", sf->getInstruments().positionCount());
    case elementRootPrst:
        return wxString::Format("Presets (%d)", sf->getPresets().positionCount());
    case elementSmpl:
    {
        Smpl * smpl = sf->getSample(id.indexElt);
        if (smpl == nullptr)
            return "Sample";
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

        return wxString::Format("%s (Sample, %s, %u Hz, Root %s, %s)",
                                A11y::toWx(smpl->display()),
                                A11y::toWx(chType),
                                rate,
                                A11y::toWx(knm->getKeyName(rootKey)),
                                A11y::toWx(loopTxt));
    }
    case elementInst:
    {
        InstPrst * inst = sf->getInstrument(id.indexElt);
        if (inst == nullptr)
            return "Instrument";
        const int zones = inst->getDivisions().positionCount();
        return wxString::Format("%s (Instrument, %d %s)",
                                A11y::toWx(inst->display()),
                                zones, zones == 1 ? "zone" : "zones");
    }
    case elementInstSmpl:
    {
        InstPrst * inst = sf->getInstrument(id.indexElt);
        Division * div = inst ? inst->getDivision(id.indexElt2) : nullptr;
        if (div == nullptr)
            return "Zone";
        std::string smplName = "Unknown";
        if (div->isSet(champ_sampleID))
        {
            if (Smpl * s = sf->getSample(div->getGen(champ_sampleID).wValue))
                smplName = s->display();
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

        return wxString::Format("%s (Zone, Keys %s-%s, Vel %u-%u)",
                                A11y::toWx(smplName),
                                A11y::toWx(knm->getKeyName(kr.byLo)),
                                A11y::toWx(knm->getKeyName(kr.byHi)),
                                vr.byLo, vr.byHi);
    }
    case elementPrst:
    {
        InstPrst * prst = sf->getPreset(id.indexElt);
        if (prst == nullptr)
            return "Preset";
        const int layers = prst->getDivisions().positionCount();
        return wxString::Format("%s (%03d:%03d Preset, %d %s)",
                                A11y::toWx(prst->getName()),
                                prst->getExtraField(champ_wBank),
                                prst->getExtraField(champ_wPreset),
                                layers, layers == 1 ? "layer" : "layers");
    }
    case elementPrstInst:
    {
        InstPrst * prst = sf->getPreset(id.indexElt);
        Division * div = prst ? prst->getDivision(id.indexElt2) : nullptr;
        if (div == nullptr)
            return "Layer";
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
        return wxString::Format("%s (Layer, Keys %s-%s)",
                                A11y::toWx(instName),
                                A11y::toWx(knm->getKeyName(kr.byLo)),
                                A11y::toWx(knm->getKeyName(kr.byHi)));
    }
    default:
        return A11y::toWx(id.toString());
    }
}

void SoundfontTreePanel::rebuildTree(const EltID &preferSelectId)
{
    if (_sm == nullptr || _tree == nullptr)
        return;

    ++_rebuildGeneration;
    _rebuildPending = false;
    _pendingRestoreId = EltID(elementUnknown);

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

    const EltID rootId(elementSf2, _sf2Index);
    wxTreeItemId rootItem = _tree->AddRoot(describeElement(rootId), -1, -1, new TreeItemPayload(rootId));
    _itemMap[makeKey(rootId)] = rootItem;

    // Samples category
    const EltID smplRootId(elementRootSmpl, _sf2Index);
    wxTreeItemId smplRoot = _tree->AppendItem(rootItem, describeElement(smplRootId), -1, -1,
                                              new TreeItemPayload(smplRootId));
    _itemMap[makeKey(smplRootId)] = smplRoot;
    const auto &samples = sf->getSamples();
    for (int pos = 0; pos < samples.positionCount(); ++pos)
    {
        Smpl * s = samples.atPosition(pos);
        if (s == nullptr || s->isHidden())
            continue;
        EltID id = s->getId();
        wxString label = describeElement(id);
        if (!matchesFilter(label))
            continue;
        wxTreeItemId node = _tree->AppendItem(smplRoot, label, -1, -1, new TreeItemPayload(id));
        _itemMap[makeKey(id)] = node;
    }

    auto appendInstOrPrstGroup = [&](const EltID &catId, const auto &collection) {
        wxTreeItemId catRoot = _tree->AppendItem(rootItem, describeElement(catId), -1, -1, new TreeItemPayload(catId));
        _itemMap[makeKey(catId)] = catRoot;
        for (int pos = 0; pos < collection.positionCount(); ++pos)
        {
            InstPrst * parentElt = collection.atPosition(pos);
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
            _itemMap[parentKey] = parentNode;
            for (const auto &p : matchingDivs)
            {
                wxTreeItemId divNode = _tree->AppendItem(parentNode, p.second, -1, -1, new TreeItemPayload(p.first));
                _itemMap[makeKey(p.first)] = divNode;
            }
            if (!filter.empty() || _expandedKeys.count(parentKey) > 0)
                _tree->Expand(parentNode);
        }
        if (!filter.empty() || _expandedKeys.count(makeKey(catId)) > 0)
            _tree->Expand(catRoot);
    };

    appendInstOrPrstGroup(EltID(elementRootInst, _sf2Index), sf->getInstruments());
    appendInstOrPrstGroup(EltID(elementRootPrst, _sf2Index), sf->getPresets());

    _tree->Expand(rootItem);
    if (!filter.empty() || _expandedKeys.count(makeKey(smplRootId)) > 0)
        _tree->Expand(smplRoot);

    wxTreeItemId target = findItemById(preferSelectId);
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

wxTreeItemId SoundfontTreePanel::findItemById(const EltID &id) const
{
    auto it = _itemMap.find(makeKey(id));
    return (it != _itemMap.end()) ? it->second : wxTreeItemId();
}

bool SoundfontTreePanel::selectById(const EltID &id)
{
    wxTreeItemId item = findItemById(id);
    if (!item.IsOk())
        return false;
    _tree->SelectItem(item);
    _tree->EnsureVisible(item);
    return true;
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
        _pendingRestoreId = selectedId();
    const uint64_t scheduledGen = _rebuildGeneration;
    CallAfter([this, scheduledGen]() {
        _rebuildPending = false;
        if (scheduledGen != _rebuildGeneration)
        {
            _pendingRestoreId = EltID(elementUnknown);
            return;
        }
        const EltID targetId = (_pendingRestoreId.typeElement != elementUnknown) ? _pendingRestoreId : selectedId();
        _pendingRestoreId = EltID(elementUnknown);
        rebuildTree(targetId);
    });
}

void SoundfontTreePanel::onElementBeingAdded(EltID id)
{
    _pendingRestoreId = id;
    scheduleRebuild();
}

void SoundfontTreePanel::onEndOfAddition()
{
    scheduleRebuild();
}

void SoundfontTreePanel::onElementUpdated(EltID id)
{
    wxTreeItemId item = findItemById(id);
    if (item.IsOk() && _tree != nullptr)
        _tree->SetItemText(item, describeElement(id));
    else
        scheduleRebuild();
}

void SoundfontTreePanel::onElementBeingDeleted(EltID id, bool /*storeExpandedState*/)
{
    wxTreeItemId deletedItem = findItemById(id);
    if (deletedItem.IsOk())
    {
        wxTreeItemId neighbor = A11y::findNeighborBeforeDelete(_tree, deletedItem);
        if (neighbor.IsOk())
        {
            if (auto * data = dynamic_cast<TreeItemPayload *>(_tree->GetItemData(neighbor)))
                _pendingRestoreId = data->id;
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
