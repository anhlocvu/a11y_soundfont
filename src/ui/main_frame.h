/***************************************************************************
**  a11y_soundfont - Main Application Frame                               **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#ifndef MAIN_FRAME_H
#define MAIN_FRAME_H

#include "confmanager.h"
#include "soundfontmanager.h"
#include <wx/notebook.h>
#include <wx/timer.h>
#include <wx/wx.h>
#include <cstdint>
#include <memory>
#include <vector>

class AudioDevice;
class AuditionBar;
class MidiDevice;
class QwertyMapper;
class SoundfontPanel;
class Synth;

class MainFrame : public wxFrame, public ISoundfontListener, public IConfListener
{
public:
    MainFrame();
    ~MainFrame() override;

    bool openSoundfontFile(const std::string &utf8Path);
    void createNewSoundfont();
    void focusInitialPane();
    bool handleGlobalKeyUp(wxKeyEvent &ev);

    // ISoundfontListener
    void onEditingDone(const std::string &editingSource, const std::vector<int> &sf2Indexes) override;
    void onSoundfontLoaded(int indexSf2) override;
    void onSoundfontClosed(int indexSf2) override;
    void onErrorEncountered(const std::string &text) override;

    // IConfListener
    void onSoundEngineConfigurationChanged() override;
    void onAudioServerConfigurationChanged() override;
    void onInterfaceChanged() override;

private:
    enum MenuIds
    {
        ID_FILE_NEW = wxID_NEW,
        ID_FILE_OPEN = wxID_OPEN,
        ID_FILE_SAVE = wxID_SAVE,
        ID_FILE_SAVE_AS = wxID_SAVEAS,
        ID_FILE_CLOSE = wxID_CLOSE,
        ID_FILE_EXIT = wxID_EXIT,
        ID_EDIT_UNDO = wxID_UNDO,
        ID_EDIT_REDO = wxID_REDO,

        ID_SAMPLE_IMPORT = wxID_HIGHEST + 100,
        ID_INST_NEW,
        ID_PRST_NEW,
        ID_BIND_SAMPLE_INST,
        ID_BIND_INST_PRST,
        ID_ITEM_DUPLICATE,
        ID_ITEM_DELETE,

        ID_VIEW_NEXT_PANE,
        ID_VIEW_PREV_PANE,
        ID_VIEW_NEXT_TAB,
        ID_VIEW_PREV_TAB,

        ID_AUDITION_QWERTY,
        ID_AUDITION_PLAY_REF,
        ID_AUDITION_PANIC,
        ID_SETTINGS_PREFS,
        ID_HELP_SHORTCUTS,

        ID_TOOL_BASE = wxID_HIGHEST + 500
    };

    void buildMenusAndAccelerators();
    void applyAudioAndSynthConfig();
    SoundfontPanel * activePanel() const;
    SoundfontPanel * findPanelBySf2(int sf2Index) const;
    void updateTabTitle(int sf2Index);
    void updateStatusAudioSummary();
    void announceStatus(const wxString &msg);

    void onOpenFile(wxCommandEvent &);
    void onSaveFile(wxCommandEvent &);
    void onSaveFileAs(wxCommandEvent &);
    bool saveSoundfontIndex(int sf2Index, bool forcePromptPath);
    void onCloseTab(wxCommandEvent &);
    void onExit(wxCommandEvent &);
    void onCloseWindow(wxCloseEvent &ev);

    void onUndo(wxCommandEvent &);
    void onRedo(wxCommandEvent &);
    void onCyclePane(bool forward);
    void onToggleQwerty(bool enabled);
    void onPlayReferenceNote();
    void toggleAuditionForElement(const EltID &id, bool stereoGroup, int key, int velocity, const wxString &playingAnnouncement);
    void syncAuditionUiState();
    void onPanic();
    void onOpenSettings(wxCommandEvent &);
    void onShowShortcutsHelp(wxCommandEvent &);
    void onCharHook(wxKeyEvent &ev);

    ConfManager * _conf = nullptr;
    SoundfontManager * _sm = nullptr;
    std::unique_ptr<Synth> _synth;
    std::unique_ptr<AudioDevice> _audioDevice;
    std::unique_ptr<MidiDevice> _midiDevice;
    std::unique_ptr<QwertyMapper> _qwerty;

    wxNotebook * _tabs = nullptr;
    wxStaticText * _liveRegion = nullptr;
    AuditionBar * _auditionBar = nullptr;
    wxStatusBar * _statusBar = nullptr;
    bool _initialFocusApplied = false;
    bool _isClosing = false;

    std::vector<std::string> _toolIdsByMenuOffset;
    EltID _activeAuditionId{elementUnknown};
    wxTimer _auditionPollTimer;
    uint64_t _lastAuditionEpoch = 0;
};

#endif // MAIN_FRAME_H
