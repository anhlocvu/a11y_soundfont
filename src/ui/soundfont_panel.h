/***************************************************************************
**  a11y_soundfont - SoundFont Tab Workspace Panel                        **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#ifndef SOUNDFONT_PANEL_H
#define SOUNDFONT_PANEL_H

#include "eltid.h"
#include "idlist.h"
#include <wx/splitter.h>
#include <wx/wx.h>
#include <functional>

class GeneratorTablePanel;
class SampleEditorPanel;
class SoundfontManager;
class SoundfontTreePanel;
class Synth;

/// Workspace panel for a single open SoundFont tab: Tree on left, contextual Editor on right.
class SoundfontPanel : public wxPanel
{
public:
    SoundfontPanel(wxWindow * parent,
                   SoundfontManager * sm,
                   Synth * synth,
                   int sf2Index,
                   std::function<void(const EltID &)> onSelectionChanged,
                   std::function<void(const wxString &)> onAnnounce,
                   std::function<void()> onRequestCycleNextPane,
                   std::function<void(const EltID &, bool)> onActivateAudition = nullptr,
                   std::function<void(const EltID &)> onAuditionStateChanged = nullptr);

    int sf2Index() const { return _sf2Index; }
    SoundfontTreePanel * treePanel() const { return _treePanel; }
    SampleEditorPanel * sampleEditor() const { return _samplePanel; }
    EltID selectedId() const;
    IdList selectedIds() const;

    void refreshAll(const EltID &preferId = EltID(elementUnknown), bool preferStereoGroup = false);
    void focusTreePane();
    void focusEditorPane();
    bool isTreeFocused() const;
    bool isEditorFocused() const;

    void createNewInstrument();
    void createNewPreset();
    void importAudioSamples(const wxArrayString &paths);
    void bindSelectedSampleToInstrument();
    void bindSelectedInstrumentToPreset();
    void deleteSelectedElement();
    void duplicateSelectedElement();
    void runToolById(const std::string &toolId);

private:
    void onTreeSelectionChanged(const EltID &id);
    void loadGeneralMetadata();
    void applyGeneralMetadata();
    void loadHeaderProperties(const EltID &id);
    void applyHeaderProperties();
    void showDetailPane(wxWindow * pane);

    SoundfontManager * _sm;
    Synth * _synth;
    int _sf2Index;
    std::function<void(const EltID &)> _onSelectionChanged;
    std::function<void(const wxString &)> _onAnnounce;
    std::function<void()> _onRequestCycleNextPane;
    std::function<void(const EltID &, bool)> _onActivateAudition;
    std::function<void(const EltID &)> _onAuditionStateChanged;

    wxSplitterWindow * _splitter = nullptr;
    SoundfontTreePanel * _treePanel = nullptr;
    wxPanel * _detailContainer = nullptr;
    wxBoxSizer * _detailSizer = nullptr;

    // General SF2 metadata view
    wxPanel * _generalPane = nullptr;
    wxTextCtrl * _txtSfName = nullptr;
    wxTextCtrl * _txtSfAuthor = nullptr;
    wxTextCtrl * _txtSfCopyright = nullptr;
    wxTextCtrl * _txtSfProduct = nullptr;
    wxTextCtrl * _txtSfComments = nullptr;

    // Inst / Prst quick rename + bank/preset header
    wxPanel * _mappingWrapper = nullptr;
    wxPanel * _instPrstHeader = nullptr;
    wxTextCtrl * _txtItemName = nullptr;
    wxTextCtrl * _txtBank = nullptr;
    wxTextCtrl * _txtPreset = nullptr;
    wxButton * _btnApplyItemHeader = nullptr;
    GeneratorTablePanel * _genPanel = nullptr;

    SampleEditorPanel * _samplePanel = nullptr;
    EltID _currentId;
};

#endif // SOUNDFONT_PANEL_H
