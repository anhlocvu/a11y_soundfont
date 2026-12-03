/***************************************************************************
**  a11y_soundfont - Main Application Frame                               **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#include "main_frame.h"
#include "a11y_helpers.h"
#include "audiodevice.h"
#include "audition_bar.h"
#include "input/abstractinputparser.h"
#include "input/inputfactory.h"
#include "keynamemanager.h"
#include "mididevice.h"
#include "output/abstractoutput.h"
#include "output/outputfactory.h"
#include "qwerty_mapper.h"
#include "sample_editor.h"
#include "settings_dialog.h"
#include "soundfont.h"
#include "soundfont_panel.h"
#include "soundfonts.h"
#include "soundfont_tree.h"
#include "synth.h"
#include "utils.h"
#include <wx/weakref.h>
#include <algorithm>
#include <array>
#include <filesystem>

MainFrame::MainFrame() :
    wxFrame(nullptr, wxID_ANY, "a11y soundfont", wxDefaultPosition, wxSize(1080, 720))
{
    SetName("a11y soundfont Main Window");
    A11y::applySystemTheme(this);
    A11y::installSysColourHandler(this);
    Utils::prepareStaticVariables();

    _conf = ConfManager::getInstance();
    _sm = SoundfontManager::getInstance();

    _synth = std::make_unique<Synth>(_sm->getSoundfonts(), _sm->getMutex());
    _midiDevice = std::make_unique<MidiDevice>(_sm, _synth.get());
    _synth->setMidiValues(_midiDevice->midiProcessor());
    _audioDevice = std::make_unique<AudioDevice>(_synth.get());
    _qwerty = std::make_unique<QwertyMapper>(_synth.get(), _conf);

    buildMenusAndAccelerators();

    auto * outerPanel = new wxPanel(this, wxID_ANY);
    A11y::applySystemTheme(outerPanel);
    auto * outerSizer = new wxBoxSizer(wxVERTICAL);

    _liveRegion = A11y::createLiveRegion(outerPanel);
    _liveRegion->SetSize(wxSize(1, 1));
    outerSizer->Add(_liveRegion, 0);

    _tabs = new wxNotebook(outerPanel, wxID_ANY);
    A11y::setAccessibleName(_tabs, "Open SoundFont Tabs");
    outerSizer->Add(_tabs, 1, wxEXPAND | wxALL, 4);

    _auditionBar = new AuditionBar(
        outerPanel,
        _qwerty->baseOctave(),
        _qwerty->velocity(),
        [this](bool en) { onToggleQwerty(en); },
        [this](int oct) {
            _qwerty->setBaseOctave(oct);
            announceStatus(wxString::Format("QWERTY base octave set to %d.", oct));
        },
        [this](int vel) {
            _qwerty->setVelocity(vel);
            announceStatus(wxString::Format("Audition velocity set to %d.", vel));
        },
        [this]() { onPlayReferenceNote(); },
        [this]() { onPanic(); },
        [this](bool calOn) {
            const double refHz = _conf ? _conf->getInt(ConfManager::SECTION_SOUND_ENGINE, "reference_pitch", 4400) / 10.0 : 440.0;
            _synth->activateCalibration(calOn, 69, refHz);
            announceStatus(calOn ? "Calibration tone A4 enabled." : "Calibration tone stopped.");
        });
    outerSizer->Add(_auditionBar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 4);

    outerPanel->SetSizer(outerSizer);

    _statusBar = CreateStatusBar(2);
    std::array<int, 2> widths = {-2, -1};
    _statusBar->SetStatusWidths(2, widths.data());

    _sm->addListener(this);
    _conf->addListener(this);

    _auditionPollTimer.SetOwner(this);
    Bind(wxEVT_TIMER, [this](wxTimerEvent &) {
        if (_isClosing || _synth == nullptr)
            return;
        const uint64_t epoch = _synth->auditionStateEpoch();
        if (epoch != _lastAuditionEpoch || (!_synth->isAuditionPlaying() && _activeAuditionId.typeElement != elementUnknown))
            syncAuditionUiState();
    }, _auditionPollTimer.GetId());

    applyAudioAndSynthConfig();

    _tabs->Bind(wxEVT_NOTEBOOK_PAGE_CHANGED, [this](wxBookCtrlEvent &) {
        if (_isClosing)
            return;
        if (SoundfontPanel * p = activePanel())
        {
            const EltID sel = p->selectedId();
            if (_qwerty != nullptr)
                _qwerty->setCurrentTarget(sel);
            if (_midiDevice != nullptr)
                _midiDevice->setCurrentId(sel);
            if (_synth != nullptr)
                _synth->setMidiTarget(sel);
            announceStatus(wxString::Format("Switched to tab %s.", _tabs->GetPageText(_tabs->GetSelection())));
        }
    });

    Bind(wxEVT_CLOSE_WINDOW, &MainFrame::onCloseWindow, this);
    Bind(wxEVT_ACTIVATE, [this](wxActivateEvent &ev) {
        if (!ev.GetActive())
        {
            if (_qwerty != nullptr)
                _qwerty->releaseAllQwertyNotes();
        }
        else if (!_initialFocusApplied && !_isClosing)
        {
            _initialFocusApplied = true;
            wxWindow * cur = wxWindow::FindFocus();
            if (cur == nullptr || cur == this)
            {
                wxWeakRef<MainFrame> weakSelf(this);
                CallAfter([weakSelf]() {
                    if (weakSelf != nullptr)
                        weakSelf->focusInitialPane();
                });
            }
        }
        ev.Skip();
    });
    Bind(wxEVT_CHAR_HOOK, &MainFrame::onCharHook, this);

    createNewSoundfont();
    updateStatusAudioSummary();
}

MainFrame::~MainFrame()
{
    _isClosing = true;
    _auditionPollTimer.Stop();
    if (_sm != nullptr)
        _sm->removeListener(this);
    if (_conf != nullptr)
        _conf->removeListener(this);

    // Halt audio, MIDI, and synth BEFORE destroying child UI panels/tabs
    if (_audioDevice != nullptr)
        _audioDevice->stopAudio();
    if (_midiDevice != nullptr)
        _midiDevice->closeMidiPort();
    if (_synth != nullptr)
    {
        _synth->setSampleFinishedCallback(nullptr);
        _synth->stopImmediate();
    }

    // Destroy child UI panels BEFORE killing SoundfontManager/TreeModel and audio singletons
    if (_tabs != nullptr)
        _tabs->DeleteAllPages();
    DestroyChildren();

    _audioDevice.reset();
    _midiDevice.reset();
    _qwerty.reset();
    _synth.reset();

    InputFactory::clear();
    SoundfontManager::kill();
    ConfManager::kill();
    KeyNameManager::kill();
}

void MainFrame::applyAudioAndSynthConfig()
{
    if (_conf == nullptr || _synth == nullptr)
        return;

    _synth->configure(_conf->getSynthConfig());

    const std::string api = _conf->getString(ConfManager::SECTION_AUDIO, "api", "wasapi");
    const std::string dev = _conf->getString(ConfManager::SECTION_AUDIO, "device", "");
    const uint32_t sr = static_cast<uint32_t>(std::max(8000, _conf->getInt(ConfManager::SECTION_AUDIO, "sample_rate", 48000)));
    const uint32_t buf = static_cast<uint32_t>(std::clamp(_conf->getInt(ConfManager::SECTION_AUDIO, "buffer_size", 512), 64, 4096));

    std::string audioErr;
    if (_audioDevice != nullptr && !_audioDevice->initAudio(api, dev, sr, buf, &audioErr))
    {
        if (!audioErr.empty())
            announceStatus("Audio error: " + A11y::toWx(audioErr));
    }

    const std::string midiPort = _conf->getString(ConfManager::SECTION_MIDI, "input", "none");
    std::string midiErr;
    if (_midiDevice != nullptr && midiPort != "none" && !midiPort.empty() &&
        !_midiDevice->openMidiPort(midiPort, &midiErr))
    {
        if (!midiErr.empty())
            announceStatus("MIDI error: " + A11y::toWx(midiErr));
    }
    else if (_midiDevice != nullptr && (midiPort == "none" || midiPort.empty()))
    {
        _midiDevice->closeMidiPort();
    }

    updateStatusAudioSummary();
}

SoundfontPanel * MainFrame::activePanel() const
{
    if (_tabs == nullptr)
        return nullptr;
    const int sel = _tabs->GetSelection();
    if (sel == wxNOT_FOUND)
        return nullptr;
    return dynamic_cast<SoundfontPanel *>(_tabs->GetPage(static_cast<size_t>(sel)));
}

SoundfontPanel * MainFrame::findPanelBySf2(int sf2Index) const
{
    if (_tabs == nullptr)
        return nullptr;
    for (size_t i = 0; i < _tabs->GetPageCount(); ++i)
    {
        auto * p = dynamic_cast<SoundfontPanel *>(_tabs->GetPage(i));
        if (p != nullptr && p->sf2Index() == sf2Index)
            return p;
    }
    return nullptr;
}

void MainFrame::updateTabTitle(int sf2Index)
{
    if (_tabs == nullptr || _sm == nullptr)
        return;
    for (size_t i = 0; i < _tabs->GetPageCount(); ++i)
    {
        auto * p = dynamic_cast<SoundfontPanel *>(_tabs->GetPage(i));
        if (p != nullptr && p->sf2Index() == sf2Index)
        {
            EltID sfId(elementSf2, sf2Index);
            std::string name = _sm->isValid(sfId) ? _sm->getQstr(sfId, champ_name) : "Untitled";
            if (name.empty())
                name = "Untitled SoundFont";
            if (_sm->isEdited(sf2Index))
                name += " *";
            _tabs->SetPageText(i, A11y::toWx(name));
            break;
        }
    }
}

void MainFrame::updateStatusAudioSummary()
{
    if (_statusBar == nullptr)
        return;
    wxString audioTxt = "Audio: Silent Mode";
    if (_audioDevice != nullptr && _audioDevice->isRunning())
    {
        audioTxt = wxString::Format("Audio: %s (%u Hz)",
                                    A11y::toWx(_audioDevice->activeDevice()),
                                    _audioDevice->activeSampleRate());
    }
    if (_midiDevice != nullptr && _midiDevice->isPortOpen())
        audioTxt += " | MIDI Active";
    _statusBar->SetStatusText(audioTxt, 1);
}

void MainFrame::announceStatus(const wxString &msg)
{
    A11y::announce(_liveRegion, _statusBar, msg);
}

void MainFrame::focusInitialPane()
{
    if (SoundfontPanel * p = activePanel())
        p->focusTreePane();
}

void MainFrame::createNewSoundfont()
{
    std::unique_ptr<AbstractInputParser> parser(InputFactory::getInput(""));
    if (parser == nullptr)
        return;
    parser->process(false);
    if (!parser->isSuccess() || parser->getSf2Index() < 0)
        return;

    const EltID sfId(elementSf2, parser->getSf2Index());
    _sm->set(sfId, champ_name, std::string("Untitled SoundFont"));
    _sm->clearNewEditing();
    _sm->markAsSaved(parser->getSf2Index());
    if (SoundfontPanel * p = findPanelBySf2(parser->getSf2Index()))
        p->refreshAll(sfId);
    updateTabTitle(parser->getSf2Index());
}

bool MainFrame::openSoundfontFile(const std::string &utf8Path)
{
    std::unique_ptr<AbstractInputParser> parser(InputFactory::getInput(utf8Path));
    if (parser == nullptr)
    {
        announceStatus("Unsupported file format.");
        return false;
    }

    parser->process(false);
    if (!parser->isSuccess())
    {
        wxMessageBox(A11y::toWx(parser->getError()), "Open SoundFont Error", wxOK | wxICON_ERROR, this);
        announceStatus("Failed to open SoundFont.");
        return false;
    }

    if (_conf != nullptr)
        _conf->addRecentFile(utf8Path);
    return true;
}

void MainFrame::onOpenFile(wxCommandEvent &)
{
    wxFileDialog dlg(this, "Open SoundFont", "", "",
                     "SoundFonts (*.sf2;*.sf3;*.sfz;*.dls;*.sfArk;*.organ)|*.sf2;*.sf3;*.sfz;*.dls;*.sfArk;*.organ|All Files (*.*)|*.*",
                     wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dlg.ShowModal() == wxID_OK)
        openSoundfontFile(A11y::toUtf8(dlg.GetPath()));
}

void MainFrame::onSaveFile(wxCommandEvent &)
{
    if (SoundfontPanel * p = activePanel())
        saveSoundfontIndex(p->sf2Index(), false);
}

void MainFrame::onSaveFileAs(wxCommandEvent &)
{
    if (SoundfontPanel * p = activePanel())
        saveSoundfontIndex(p->sf2Index(), true);
}

bool MainFrame::saveSoundfontIndex(int sf2Index, bool forcePromptPath)
{
    if (_sm == nullptr)
        return false;
    EltID sfId(elementSf2, sf2Index);
    if (!_sm->isValid(sfId))
        return false;

    std::string targetPath = _sm->getQstr(sfId, champ_filenameInitial);
    if (forcePromptPath || targetPath.empty())
    {
        wxFileDialog dlg(
            this, "Save / Export SoundFont", "",
            A11y::toWx(_sm->getQstr(sfId, champ_name)),
            "SF2 SoundFont (*.sf2)|*.sf2|SF3 Compressed (*.sf3)|*.sf3|SFZ Instruments (*.sfz)|*.sfz|DLS Bank (*.dls)|*.dls|CSV Metadata (*.csv)|*.csv",
            wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
        if (dlg.ShowModal() != wxID_OK)
            return false;
        targetPath = A11y::toUtf8(dlg.GetPath());
    }

    std::unique_ptr<AbstractOutput> output(OutputFactory::getOutput(targetPath));
    if (output == nullptr)
    {
        wxMessageBox("Unsupported output file extension.", "Save Error", wxOK | wxICON_ERROR, this);
        return false;
    }

    output->process(sf2Index, false);
    if (!output->isSuccess())
    {
        wxMessageBox(A11y::toWx(output->getError()), "Save Error", wxOK | wxICON_ERROR, this);
        return false;
    }

    updateTabTitle(sf2Index);
    announceStatus(wxString::Format("Saved %s.", A11y::toWx(Utils::pathToUtf8(Utils::pathFromUtf8(targetPath).filename()))));
    return true;
}

void MainFrame::onCloseTab(wxCommandEvent &)
{
    SoundfontPanel * p = activePanel();
    if (p == nullptr || _sm == nullptr)
        return;

    const int sf2Idx = p->sf2Index();
    if (_sm->isEdited(sf2Idx))
    {
        const int ans = wxMessageBox("Save changes to this SoundFont before closing?",
                                     "Unsaved Changes", wxYES_NO | wxCANCEL | wxICON_QUESTION, this);
        if (ans == wxCANCEL)
            return;
        if (ans == wxYES && !saveSoundfontIndex(sf2Idx, false))
            return;
    }

    if (_synth != nullptr)
        _synth->stopImmediate();
    _activeAuditionId = EltID(elementUnknown);
    syncAuditionUiState();
    _sm->remove(EltID(elementSf2, sf2Idx));
}

void MainFrame::onExit(wxCommandEvent &)
{
    Close(false);
}

void MainFrame::onCloseWindow(wxCloseEvent &ev)
{
    if (ev.CanVeto() && _sm != nullptr && _tabs != nullptr)
    {
        for (size_t i = 0; i < _tabs->GetPageCount(); ++i)
        {
            if (auto * p = dynamic_cast<SoundfontPanel *>(_tabs->GetPage(i)))
            {
                if (_sm->isEdited(p->sf2Index()))
                {
                    _tabs->SetSelection(i);
                    const int ans = wxMessageBox(
                        wxString::Format("Save changes to %s before exiting?", _tabs->GetPageText(i)),
                        "Unsaved Changes", wxYES_NO | wxCANCEL | wxICON_QUESTION, this);
                    if (ans == wxCANCEL)
                    {
                        ev.Veto();
                        return;
                    }
                    if (ans == wxYES && !saveSoundfontIndex(p->sf2Index(), false))
                    {
                        ev.Veto();
                        return;
                    }
                }
            }
        }
    }
    Destroy();
}

void MainFrame::onUndo(wxCommandEvent &)
{
    SoundfontPanel * p = activePanel();
    if (p == nullptr || _sm == nullptr)
        return;
    if (!_sm->isUndoable(p->sf2Index()))
    {
        announceStatus("Nothing to undo.");
        return;
    }
    _sm->undo(p->sf2Index());
    p->refreshAll();
    announceStatus("Undid last action.");
}

void MainFrame::onRedo(wxCommandEvent &)
{
    SoundfontPanel * p = activePanel();
    if (p == nullptr || _sm == nullptr)
        return;
    if (!_sm->isRedoable(p->sf2Index()))
    {
        announceStatus("Nothing to redo.");
        return;
    }
    _sm->redo(p->sf2Index());
    p->refreshAll();
    announceStatus("Redid action.");
}

void MainFrame::onCyclePane(bool forward)
{
    SoundfontPanel * p = activePanel();
    if (p == nullptr)
    {
        if (_auditionBar != nullptr)
        {
            _auditionBar->focusPrimaryControl();
            announceStatus("Focused Audition Bar.");
        }
        return;
    }

    const bool inTree = p->isTreeFocused();
    const bool inEditor = p->isEditorFocused();

    if (forward)
    {
        if (inTree)
        {
            p->focusEditorPane();
            announceStatus("Focused Editor Detail Pane.");
        }
        else if (inEditor)
        {
            _auditionBar->focusPrimaryControl();
            announceStatus("Focused Audition Bar.");
        }
        else
        {
            p->focusTreePane();
            announceStatus("Focused SoundFont Hierarchy Tree.");
        }
    }
    else
    {
        if (inTree)
        {
            _auditionBar->focusPrimaryControl();
            announceStatus("Focused Audition Bar.");
        }
        else if (inEditor)
        {
            p->focusTreePane();
            announceStatus("Focused SoundFont Hierarchy Tree.");
        }
        else
        {
            p->focusEditorPane();
            announceStatus("Focused Editor Detail Pane.");
        }
    }
}

void MainFrame::onToggleQwerty(bool enabled)
{
    if (_qwerty != nullptr)
        _qwerty->setAuditionEnabled(enabled);
    if (_auditionBar != nullptr)
        _auditionBar->setQwertyEnabled(enabled);
    if (wxMenuBar * mb = GetMenuBar())
        mb->Check(ID_AUDITION_QWERTY, enabled);
    announceStatus(enabled ? "Live QWERTY piano audition enabled." : "Live QWERTY piano audition disabled.");
}

void MainFrame::syncAuditionUiState()
{
    const bool playing = (_synth != nullptr && _synth->isAuditionPlaying());
    if (_synth != nullptr)
        _lastAuditionEpoch = _synth->auditionStateEpoch();

    if (!playing)
    {
        _activeAuditionId = EltID(elementUnknown);
        if (_auditionPollTimer.IsRunning())
            _auditionPollTimer.Stop();
    }
    else if (!_auditionPollTimer.IsRunning())
    {
        _auditionPollTimer.Start(100);
    }

    if (_auditionBar != nullptr)
        _auditionBar->setReferencePlaying(playing);

    if (_tabs != nullptr)
    {
        for (size_t i = 0; i < _tabs->GetPageCount(); ++i)
        {
            if (auto * p = dynamic_cast<SoundfontPanel *>(_tabs->GetPage(i)))
            {
                if (SampleEditorPanel * ed = p->sampleEditor())
                    ed->refreshAuditionState(_activeAuditionId);
            }
        }
    }
}

void MainFrame::toggleAuditionForElement(const EltID &id, bool stereoGroup, int key, int velocity,
                                         const wxString &playingAnnouncement)
{
    if (_synth == nullptr)
        return;

    if (_synth->isAuditionPlaying() && _activeAuditionId == id)
    {
        _synth->stop(true, true);
        _activeAuditionId = EltID(elementUnknown);
        syncAuditionUiState();
        announceStatus("Playback stopped.");
        return;
    }

    _synth->stop(true, true);
    _synth->setStereo(stereoGroup);
    EltID idCopy = id;
    if (id.typeElement == elementSmpl && _sm != nullptr && _sm->isValid(idCopy))
    {
        Sound * sound = _sm->getSound(id);
        const bool hasLoop = sound != nullptr &&
                             sound->getUInt32(champ_dwEndLoop) > sound->getUInt32(champ_dwStartLoop);
        _synth->setLoopEnabled(hasLoop);
    }
    _activeAuditionId = id;
    _synth->play(id, -1, key, velocity);
    syncAuditionUiState();
    announceStatus(playingAnnouncement);
}

void MainFrame::onPlayReferenceNote()
{
    SoundfontPanel * p = activePanel();
    if (p == nullptr || _synth == nullptr)
        return;

    const EltID id = p->selectedId();
    const bool isPlayable = (id.typeElement == elementSmpl || id.typeElement == elementInst ||
                             id.typeElement == elementInstSmpl || id.typeElement == elementPrst ||
                             id.typeElement == elementPrstInst);
    if (!isPlayable)
    {
        if (_synth->isAuditionPlaying())
        {
            _synth->stop(true, true);
            _activeAuditionId = EltID(elementUnknown);
            syncAuditionUiState();
            announceStatus("Playback stopped.");
            return;
        }
        announceStatus("Select a Sample, Instrument, Preset, or Zone to audition.");
        return;
    }

    const int midiNote = std::clamp((_qwerty->baseOctave() + 1) * 12, 0, 127);
    const int playKey = (id.typeElement == elementSmpl) ? -1 : midiNote;
    const bool stereoGroup = (p->treePanel() != nullptr && p->treePanel()->isStereoGroupSelected());
    const wxString msg = (id.typeElement == elementSmpl)
        ? (stereoGroup ? wxString("Auditioning stereo sample.") : wxString("Auditioning sample."))
        : wxString::Format("Playing reference note %s.",
                           A11y::toWx(KeyNameManager::getInstance()->getKeyName(midiNote)));
    toggleAuditionForElement(id, stereoGroup, playKey, _qwerty->velocity(), msg);
}

void MainFrame::onPanic()
{
    if (_qwerty != nullptr)
        _qwerty->releaseAllQwertyNotes();
    if (_synth != nullptr)
        _synth->stop(true, true);
    _activeAuditionId = EltID(elementUnknown);
    syncAuditionUiState();
    announceStatus("All notes off.");
}

void MainFrame::onOpenSettings(wxCommandEvent &)
{
    SettingsDialog dlg(this, _conf, _audioDevice.get(), _midiDevice.get());
    if (dlg.ShowModal() == wxID_OK)
    {
        dlg.applyChanges();
        if (_qwerty != nullptr)
        {
            _qwerty->setBaseOctave(_conf->getInt(ConfManager::SECTION_KEYBOARD, "octave_offset", _qwerty->baseOctave()));
            _qwerty->refreshMapping();
            if (_auditionBar != nullptr)
                _auditionBar->setOctave(_qwerty->baseOctave());
        }
        announceStatus("Preferences saved.");
    }
}

void MainFrame::onCharHook(wxKeyEvent &ev)
{
    if (ev.ControlDown() && !ev.AltDown())
    {
        const int kc = ev.GetKeyCode();
        const wxUint32 raw = ev.GetRawKeyCode();
        if (kc == WXK_TAB && _tabs != nullptr && _tabs->GetPageCount() > 1)
        {
            _tabs->AdvanceSelection(!ev.ShiftDown());
            return;
        }
        if (!ev.ShiftDown() && (kc == ',' || raw == 0xBC))
        {
            wxCommandEvent cmd(wxEVT_MENU, ID_SETTINGS_PREFS);
            ProcessWindowEvent(cmd);
            return;
        }
        if (ev.ShiftDown() && (kc == 'I' || kc == 'i'))
        {
            wxCommandEvent cmd(wxEVT_MENU, ID_INST_NEW);
            ProcessWindowEvent(cmd);
            return;
        }
        if (ev.ShiftDown() && (kc == 'P' || kc == 'p'))
        {
            wxCommandEvent cmd(wxEVT_MENU, ID_PRST_NEW);
            ProcessWindowEvent(cmd);
            return;
        }
    }

    if (_qwerty != nullptr && _qwerty->handleKeyDown(ev, wxWindow::FindFocus()))
        return;
    ev.Skip();
}

bool MainFrame::handleGlobalKeyUp(wxKeyEvent &ev)
{
    return _qwerty != nullptr && _qwerty->handleKeyUp(ev);
}

void MainFrame::onEditingDone(const std::string & /*editingSource*/, const std::vector<int> &sf2Indexes)
{
    for (int sf2 : sf2Indexes)
        updateTabTitle(sf2);
}

void MainFrame::onSoundfontLoaded(int indexSf2)
{
    if (_tabs == nullptr || _sm == nullptr || indexSf2 < 0 || findPanelBySf2(indexSf2) != nullptr)
        return;
    EltID sfId(elementSf2, indexSf2);
    if (!_sm->isValid(sfId))
        return;

    auto * panel = new SoundfontPanel(
        _tabs, _sm, _synth.get(), indexSf2,
        [this](const EltID &id) {
            if (_qwerty != nullptr)
                _qwerty->setCurrentTarget(id);
            if (_midiDevice != nullptr)
                _midiDevice->setCurrentId(id);
            if (_synth != nullptr)
                _synth->setMidiTarget(id);
        },
        [this](const wxString &msg) { announceStatus(msg); },
        [this]() { onCyclePane(true); },
        [this](const EltID &id, bool stereoGroup) {
            const int key = (id.typeElement == elementSmpl) ? -1 : 60;
            toggleAuditionForElement(id, stereoGroup, key, _qwerty ? _qwerty->velocity() : 100,
                                     stereoGroup ? "Auditioning stereo sample." : "Auditioning selected element.");
        },
        [this](const EltID &id) {
            _activeAuditionId = id;
            syncAuditionUiState();
        });

    std::string title = _sm->getQstr(sfId, champ_name);
    if (title.empty())
        title = "Untitled SoundFont";
    _tabs->AddPage(panel, A11y::toWx(title), true);
    panel->focusTreePane();
    announceStatus(wxString::Format("Loaded SoundFont %s.", A11y::toWx(title)));
}

void MainFrame::onSoundfontClosed(int indexSf2)
{
    if (_tabs == nullptr)
        return;
    for (size_t i = 0; i < _tabs->GetPageCount(); ++i)
    {
        auto * p = dynamic_cast<SoundfontPanel *>(_tabs->GetPage(i));
        if (p != nullptr && p->sf2Index() == indexSf2)
        {
            _tabs->DeletePage(i);
            announceStatus("Closed SoundFont tab.");
            if (SoundfontPanel * rem = activePanel())
                rem->focusTreePane();
            break;
        }
    }
}

void MainFrame::onErrorEncountered(const std::string &text)
{
    announceStatus(A11y::toWx(text));
    wxMessageBox(A11y::toWx(text), "a11y soundfont Error", wxOK | wxICON_ERROR, this);
}

void MainFrame::onSoundEngineConfigurationChanged()
{
    if (_synth != nullptr && _conf != nullptr)
        _synth->configure(_conf->getSynthConfig());
}

void MainFrame::onAudioServerConfigurationChanged()
{
    applyAudioAndSynthConfig();
}

void MainFrame::onInterfaceChanged()
{
    if (_tabs == nullptr)
        return;
    for (size_t i = 0; i < _tabs->GetPageCount(); ++i)
    {
        if (auto * p = dynamic_cast<SoundfontPanel *>(_tabs->GetPage(i)))
            p->refreshAll();
    }
}
