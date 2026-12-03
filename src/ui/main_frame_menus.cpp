/***************************************************************************
**  a11y_soundfont - Main Frame Menus, Accelerators, and Shortcuts Help   **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#include "main_frame.h"
#include "a11y_helpers.h"
#include "qwerty_mapper.h"
#include "soundfont_panel.h"
#include "toolregistry.h"

void MainFrame::buildMenusAndAccelerators()
{
    auto * menuBar = new wxMenuBar();

    auto * fileMenu = new wxMenu();
    fileMenu->Append(ID_FILE_NEW, "&New SoundFont\tCtrl+N");
    fileMenu->Append(ID_FILE_OPEN, "&Open SoundFont...\tCtrl+O");
    fileMenu->Append(ID_FILE_SAVE, "&Save SoundFont\tCtrl+S");
    fileMenu->Append(ID_FILE_SAVE_AS, "Save &As / Export...\tCtrl+Shift+S");
    fileMenu->AppendSeparator();
    fileMenu->Append(ID_FILE_CLOSE, "&Close Tab\tCtrl+W");
    fileMenu->Append(ID_SETTINGS_PREFS, "&Preferences && Audio/MIDI Settings...\tCtrl+,");
    fileMenu->AppendSeparator();
    fileMenu->Append(ID_FILE_EXIT, "E&xit\tAlt+F4");
    menuBar->Append(fileMenu, "&File");

    auto * editMenu = new wxMenu();
    editMenu->Append(ID_EDIT_UNDO, "&Undo\tCtrl+Z");
    editMenu->Append(ID_EDIT_REDO, "&Redo\tCtrl+Y");
    editMenu->AppendSeparator();
    editMenu->Append(ID_ITEM_DUPLICATE, "D&uplicate Selected\tCtrl+D");
    editMenu->Append(ID_ITEM_DELETE, "&Delete Selected");
    menuBar->Append(editMenu, "&Edit");

    auto * buildMenu = new wxMenu();
    buildMenu->Append(ID_SAMPLE_IMPORT, "&Import Audio Samples...\tCtrl+I");
    buildMenu->Append(ID_INST_NEW, "New &Instrument\tCtrl+Shift+I");
    buildMenu->Append(ID_PRST_NEW, "New &Preset\tCtrl+Shift+P");
    buildMenu->AppendSeparator();
    buildMenu->Append(ID_BIND_SAMPLE_INST, "&Bind Sample to Instrument...");
    buildMenu->Append(ID_BIND_INST_PRST, "Bind Instrument to &Preset...");
    menuBar->Append(buildMenu, "&Authoring");

    auto * toolsMenu = new wxMenu();
    ToolRegistry reg;
    const auto &allTools = reg.allTools();
    _toolIdsByMenuOffset.clear();
    for (size_t i = 0; i < allTools.size(); ++i)
    {
        const int menuId = ID_TOOL_BASE + static_cast<int>(i);
        _toolIdsByMenuOffset.push_back(allTools[i]->id());
        toolsMenu->Append(menuId, A11y::toWx("[" + allTools[i]->category() + "] " + allTools[i]->name()));
        Bind(wxEVT_MENU, [this, idx = i](wxCommandEvent &) {
            if (SoundfontPanel * p = activePanel())
                p->runToolById(_toolIdsByMenuOffset[idx]);
        }, menuId);
    }
    menuBar->Append(toolsMenu, "&Tools");

    auto * navMenu = new wxMenu();
    navMenu->Append(ID_VIEW_NEXT_PANE, "Focus &Next Pane\tF6");
    navMenu->Append(ID_VIEW_PREV_PANE, "Focus &Previous Pane\tShift+F6");
    navMenu->Append(ID_VIEW_NEXT_TAB, "Ne&xt SoundFont Tab\tCtrl+Tab");
    navMenu->Append(ID_VIEW_PREV_TAB, "Pre&vious SoundFont Tab\tCtrl+Shift+Tab");
    navMenu->AppendSeparator();
    navMenu->AppendCheckItem(ID_AUDITION_QWERTY, "Live &QWERTY Piano Audition\tF8");
    navMenu->Append(ID_AUDITION_PLAY_REF, "Play &Reference Note\tF9");
    navMenu->Append(ID_AUDITION_PANIC, "&Panic: Stop All Notes\tF12");
    menuBar->Append(navMenu, "A&udition");

    auto * helpMenu = new wxMenu();
    helpMenu->Append(ID_HELP_SHORTCUTS, "&Keyboard Shortcuts && NVDA Guide...\tF1");
    menuBar->Append(helpMenu, "&Help");

    SetMenuBar(menuBar);

    std::vector<wxAcceleratorEntry> accels = {
        {wxACCEL_CTRL, 'N', ID_FILE_NEW},
        {wxACCEL_CTRL, 'O', ID_FILE_OPEN},
        {wxACCEL_CTRL, 'S', ID_FILE_SAVE},
        {wxACCEL_CTRL | wxACCEL_SHIFT, 'S', ID_FILE_SAVE_AS},
        {wxACCEL_CTRL, 'W', ID_FILE_CLOSE},
        {wxACCEL_CTRL, 'Z', ID_EDIT_UNDO},
        {wxACCEL_CTRL, 'Y', ID_EDIT_REDO},
        {wxACCEL_CTRL, 'I', ID_SAMPLE_IMPORT},
        {wxACCEL_CTRL | wxACCEL_SHIFT, 'I', ID_INST_NEW},
        {wxACCEL_CTRL | wxACCEL_SHIFT, 'P', ID_PRST_NEW},
        {wxACCEL_CTRL, 'D', ID_ITEM_DUPLICATE},
        {wxACCEL_NORMAL, WXK_F6, ID_VIEW_NEXT_PANE},
        {wxACCEL_SHIFT, WXK_F6, ID_VIEW_PREV_PANE},
        {wxACCEL_NORMAL, WXK_F8, ID_AUDITION_QWERTY},
        {wxACCEL_NORMAL, WXK_F9, ID_AUDITION_PLAY_REF},
        {wxACCEL_NORMAL, WXK_F12, ID_AUDITION_PANIC},
        {wxACCEL_NORMAL, WXK_F1, ID_HELP_SHORTCUTS}
    };
    SetAcceleratorTable(wxAcceleratorTable(static_cast<int>(accels.size()), accels.data()));

    Bind(wxEVT_MENU, [this](wxCommandEvent &) { createNewSoundfont(); }, ID_FILE_NEW);
    Bind(wxEVT_MENU, &MainFrame::onOpenFile, this, ID_FILE_OPEN);
    Bind(wxEVT_MENU, &MainFrame::onSaveFile, this, ID_FILE_SAVE);
    Bind(wxEVT_MENU, &MainFrame::onSaveFileAs, this, ID_FILE_SAVE_AS);
    Bind(wxEVT_MENU, &MainFrame::onCloseTab, this, ID_FILE_CLOSE);
    Bind(wxEVT_MENU, &MainFrame::onExit, this, ID_FILE_EXIT);
    Bind(wxEVT_MENU, &MainFrame::onUndo, this, ID_EDIT_UNDO);
    Bind(wxEVT_MENU, &MainFrame::onRedo, this, ID_EDIT_REDO);

    Bind(wxEVT_MENU, [this](wxCommandEvent &) {
        SoundfontPanel * p = activePanel();
        if (p == nullptr)
            return;
        wxFileDialog dlg(this, "Import Audio Samples", "", "",
                         "Audio Files (*.wav;*.flac;*.ogg)|*.wav;*.flac;*.ogg|All Files (*.*)|*.*",
                         wxFD_OPEN | wxFD_FILE_MUST_EXIST | wxFD_MULTIPLE);
        if (dlg.ShowModal() == wxID_OK)
        {
            wxArrayString paths;
            dlg.GetPaths(paths);
            p->importAudioSamples(paths);
        }
    }, ID_SAMPLE_IMPORT);
    Bind(wxEVT_MENU, [this](wxCommandEvent &) { if (auto * p = activePanel()) p->createNewInstrument(); }, ID_INST_NEW);
    Bind(wxEVT_MENU, [this](wxCommandEvent &) { if (auto * p = activePanel()) p->createNewPreset(); }, ID_PRST_NEW);
    Bind(wxEVT_MENU, [this](wxCommandEvent &) { if (auto * p = activePanel()) p->bindSelectedSampleToInstrument(); }, ID_BIND_SAMPLE_INST);
    Bind(wxEVT_MENU, [this](wxCommandEvent &) { if (auto * p = activePanel()) p->bindSelectedInstrumentToPreset(); }, ID_BIND_INST_PRST);
    Bind(wxEVT_MENU, [this](wxCommandEvent &) { if (auto * p = activePanel()) p->duplicateSelectedElement(); }, ID_ITEM_DUPLICATE);
    Bind(wxEVT_MENU, [this](wxCommandEvent &) { if (auto * p = activePanel()) p->deleteSelectedElement(); }, ID_ITEM_DELETE);

    Bind(wxEVT_MENU, [this](wxCommandEvent &) { onCyclePane(true); }, ID_VIEW_NEXT_PANE);
    Bind(wxEVT_MENU, [this](wxCommandEvent &) { onCyclePane(false); }, ID_VIEW_PREV_PANE);
    Bind(wxEVT_MENU, [this](wxCommandEvent &) {
        if (_tabs != nullptr && _tabs->GetPageCount() > 1)
            _tabs->AdvanceSelection(true);
    }, ID_VIEW_NEXT_TAB);
    Bind(wxEVT_MENU, [this](wxCommandEvent &) {
        if (_tabs != nullptr && _tabs->GetPageCount() > 1)
            _tabs->AdvanceSelection(false);
    }, ID_VIEW_PREV_TAB);
    Bind(wxEVT_MENU, [this](wxCommandEvent &) { if (_qwerty != nullptr) onToggleQwerty(!_qwerty->isAuditionEnabled()); }, ID_AUDITION_QWERTY);
    Bind(wxEVT_MENU, [this](wxCommandEvent &) { onPlayReferenceNote(); }, ID_AUDITION_PLAY_REF);
    Bind(wxEVT_MENU, [this](wxCommandEvent &) { onPanic(); }, ID_AUDITION_PANIC);
    Bind(wxEVT_MENU, &MainFrame::onOpenSettings, this, ID_SETTINGS_PREFS);
    Bind(wxEVT_MENU, &MainFrame::onShowShortcutsHelp, this, ID_HELP_SHORTCUTS);
}

void MainFrame::onShowShortcutsHelp(wxCommandEvent &)
{
    const wxString text =
        "Keyboard & NVDA Navigation Guide:\r\n\r\n"
        "F6 / Shift+F6: Cycle focus (Tree -> Editor Pane -> Audition Bar)\r\n"
        "Ctrl+Tab / Ctrl+Shift+Tab: Switch open SoundFont tabs\r\n"
        "Ctrl+PageUp / Ctrl+PageDown: Switch Generators / Modulators sub-tabs\r\n"
        "Up/Down/Left/Right in Tree: Navigate Samples, Instruments, Presets & Zones\r\n"
        "Space / Shift+Up/Down / Ctrl+A / Esc in Tree: Multi-mark items for batch Bind/Tools/Delete\r\n"
        "Enter / F2 in Generator or Modulator Table: Open accessible parameter editor\r\n"
        "Delete in Tree or Tables: Delete selected item or reset parameter\r\n"
        "F8: Toggle Live QWERTY Piano Audition (Z..M / Q..P keys)\r\n"
        "F9: Play / Stop Reference Note on selected element\r\n"
        "F12: Panic (Stop all active notes)\r\n"
        "Ctrl+N / Ctrl+O / Ctrl+S / Ctrl+Shift+S / Ctrl+W: File commands\r\n"
        "Ctrl+I: Import Samples | Ctrl+Shift+I: New Instrument | Ctrl+Shift+P: New Preset\r\n"
        "Ctrl+Z / Ctrl+Y: Undo / Redo | Ctrl+,: Preferences & Audio/MIDI Settings";

    A11y::showAccessibleTextReport(this, "Keyboard Shortcuts & NVDA Guide", text);
}
