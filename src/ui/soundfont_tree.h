/***************************************************************************
**  a11y_soundfont - NVDA-accessible SoundFont Tree Panel                 **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#ifndef SOUNDFONT_TREE_H
#define SOUNDFONT_TREE_H

#include "eltid.h"
#include "idlist.h"
#include "treemodel.h"
#include <wx/treectrl.h>
#include <wx/wx.h>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>

class SoundfontManager;

/// Wraps wxTreeCtrl with verbose NVDA node descriptions, keyboard multi-mark, search filter, and ITreeModelListener sync.
class SoundfontTreePanel : public wxPanel, public ITreeModelListener
{
public:
    SoundfontTreePanel(wxWindow * parent,
                       SoundfontManager * sm,
                       int sf2Index,
                       std::function<void(const EltID &)> onSelectionChanged,
                       std::function<void(const EltID &)> onActivateAudition,
                       std::function<void()> onRequestDelete,
                       std::function<void(const wxString &)> onAnnounce = nullptr);
    ~SoundfontTreePanel() override;

    void rebuildTree(const EltID &preferSelectId = EltID(elementUnknown),
                     bool preferStereoGroup = false);
    bool selectById(const EltID &id, bool preferStereoGroup = false);
    void refreshSamplePresentation(const EltID &id);
    EltID selectedId() const;
    bool isStereoGroupSelected() const;
    EltID selectedStereoPartner() const;
    IdList selectedIds() const;
    void clearMarkedSelection(bool announceCleared = false);
    void unmarkIds(const IdList &ids);
    EltID elementIdForItem(const wxTreeItemId &item) const;
    wxTreeItemId findNeighborForSelected() const;
    EltID findSurvivingNeighbor(const IdList &excluding, bool * outIsStereoGroup = nullptr) const;
    void focusTree();
    wxTreeCtrl * treeCtrl() const { return _tree; }

    // ITreeModelListener overrides
    void onElementBeingAdded(EltID id) override;
    void onEndOfAddition() override;
    void onElementUpdated(EltID id) override;
    void onElementBeingDeleted(EltID id, bool storeExpandedState) override;
    void onEndOfDeletion() override;
    void onVisibilityChanged(EltID id) override;

private:
    struct TreeItemPayload : public wxTreeItemData
    {
        explicit TreeItemPayload(const EltID &eltId,
                                 const EltID &partner = EltID(elementUnknown),
                                 bool stereoGroup = false) :
            id(eltId),
            partnerId(partner),
            isStereoGroup(stereoGroup)
        {}
        EltID id;
        EltID partnerId;
        bool isStereoGroup = false;
    };

    static std::string makeKey(const EltID &id);
    static std::string makeStereoGroupKey(const EltID &idA, const EltID &idB);
    std::string keyForItem(const wxTreeItemId &item) const;
    bool isStereoGroupItem(const wxTreeItemId &item) const;
    bool isMarkableItem(const wxTreeItemId &item) const;
    static bool isMarkableType(ElementType type);
    wxString describeElement(const EltID &id) const;
    wxString describeStereoGroup(const EltID &leftId, const EltID &rightId) const;
    wxString shortElementName(const wxTreeItemId &item) const;
    wxString shortElementName(const EltID &id) const;
    void updateItemPresentation(const wxTreeItemId &item);
    void refreshSubtreePresentation(const wxTreeItemId &node);
    void collectMarkedInSubtree(const wxTreeItemId &node, IdList &out) const;
    size_t visibleMarkedCount() const;
    void toggleMarkCurrent();
    void rangeSelectStep(bool moveDown);
    void selectAllInCurrentGroup();
    void scheduleRebuild();
    void schedulePairVerify(int instIdx);
    wxTreeItemId findItemById(const EltID &id, bool preferStereoGroup = false) const;

    SoundfontManager * _sm;
    int _sf2Index;
    TreeModel * _model = nullptr;

    wxTextCtrl * _filterBox = nullptr;
    wxButton * _btnClearFilter = nullptr;
    wxTreeCtrl * _tree = nullptr;

    std::function<void(const EltID &)> _onSelectionChanged;
    std::function<void(const EltID &)> _onActivateAudition;
    std::function<void()> _onRequestDelete;
    std::function<void(const wxString &)> _onAnnounce;

    std::map<std::string, wxTreeItemId> _itemMap;
    std::map<std::string, wxTreeItemId> _groupMapByMemberKey;
    std::set<std::string> _expandedKeys;
    std::set<std::string> _markedKeys;
    std::set<std::string> _rangePreKeys;
    bool _inRangeSelect = false;
    bool _settingSelectionFromRange = false;
    std::string _anchorKey;
    EltID _pendingRestoreId;
    bool _pendingRestoreGroup = false;
    uint64_t _rebuildGeneration = 0;
    bool _rebuildPending = false;
    std::set<int> _pendingPairCheckInsts;
    bool _pairVerifyPending = false;
    bool _ignoreSelectionEvents = false;
};

#endif // SOUNDFONT_TREE_H
