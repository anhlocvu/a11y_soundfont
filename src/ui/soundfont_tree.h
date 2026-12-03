/***************************************************************************
**  a11y_soundfont - NVDA-accessible SoundFont Tree Panel                 **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#ifndef SOUNDFONT_TREE_H
#define SOUNDFONT_TREE_H

#include "eltid.h"
#include "treemodel.h"
#include <wx/treectrl.h>
#include <wx/wx.h>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>

class SoundfontManager;

/// Wraps wxTreeCtrl with verbose NVDA node descriptions, search filter, and ITreeModelListener sync.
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

    void rebuildTree(const EltID &preferSelectId = EltID(elementUnknown));
    bool selectById(const EltID &id);
    EltID selectedId() const;
    EltID elementIdForItem(const wxTreeItemId &item) const;
    wxTreeItemId findNeighborForSelected() const;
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
        explicit TreeItemPayload(const EltID &eltId) : id(eltId) {}
        EltID id;
    };

    static std::string makeKey(const EltID &id);
    wxString describeElement(const EltID &id) const;
    void scheduleRebuild();
    wxTreeItemId findItemById(const EltID &id) const;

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
    std::set<std::string> _expandedKeys;
    EltID _pendingRestoreId;
    uint64_t _rebuildGeneration = 0;
    bool _rebuildPending = false;
    bool _ignoreSelectionEvents = false;
};

#endif // SOUNDFONT_TREE_H
