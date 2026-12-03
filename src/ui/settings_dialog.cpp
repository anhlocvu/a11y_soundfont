/***************************************************************************
**  a11y_soundfont - Accessible Audio/MIDI/Synth/A11y Settings Dialog     **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#include "settings_dialog.h"
#include "a11y_helpers.h"
#include "confmanager.h"
#include "mididevice.h"
#include <wx/notebook.h>
#include <algorithm>
#include <cmath>

SettingsDialog::SettingsDialog(wxWindow * parent,
                               ConfManager * conf,
                               AudioDevice * audioDevice,
                               MidiDevice * midiDevice) :
    wxDialog(parent, wxID_ANY, "Preferences & Audio/MIDI Settings",
             wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    _conf(conf),
    _audioDevice(audioDevice),
    _midiDevice(midiDevice)
{
    A11y::applySystemTheme(this);
    A11y::installSysColourHandler(this);
    auto * topSizer = new wxBoxSizer(wxVERTICAL);
    auto * notebook = new wxNotebook(this, wxID_ANY);
    A11y::setAccessibleName(notebook, "Settings Categories");

    // --- Tab 1: Audio & MIDI ---
    auto * audioPage = new wxPanel(notebook, wxID_ANY);
    A11y::applySystemTheme(audioPage);
    auto * audioGrid = new wxFlexGridSizer(2, 8, 8);
    audioGrid->AddGrowableCol(1, 1);

    wxArrayString apiChoices;
    if (_audioDevice != nullptr)
    {
        _hosts = _audioDevice->getHostInfos();
        for (const auto &h : _hosts)
            apiChoices.Add(A11y::toWx(h.displayName));
    }
    if (apiChoices.IsEmpty())
        apiChoices.Add("(Default / Silent Mode)");
    _choAudioApi = A11y::addChoiceField(audioPage, audioGrid, "Audio &Host API:", apiChoices);

    const std::string savedApi = _conf ? _conf->getString(ConfManager::SECTION_AUDIO, "api", "wasapi") : "wasapi";
    int apiIdx = 0;
    for (size_t i = 0; i < _hosts.size(); ++i)
    {
        if (_hosts[i].apiName == savedApi)
        {
            apiIdx = static_cast<int>(i);
            break;
        }
    }
    _choAudioApi->SetSelection(apiIdx);

    _choAudioDev = A11y::addChoiceField(audioPage, audioGrid, "Audio &Output Device:", wxArrayString{});
    populateDevicesForSelectedApi();

    wxArrayString srChoices;
    srChoices.Add("44100");
    srChoices.Add("48000");
    srChoices.Add("88200");
    srChoices.Add("96000");
    _choSampleRate = A11y::addChoiceField(audioPage, audioGrid, "Sample &Rate (Hz):", srChoices);
    const int savedSr = _conf ? _conf->getInt(ConfManager::SECTION_AUDIO, "sample_rate", 48000) : 48000;
    _choSampleRate->SetStringSelection(wxString::Format("%d", savedSr));
    if (_choSampleRate->GetSelection() == wxNOT_FOUND)
        _choSampleRate->SetSelection(1);

    wxArrayString bufChoices;
    bufChoices.Add("128");
    bufChoices.Add("256");
    bufChoices.Add("512");
    bufChoices.Add("1024");
    bufChoices.Add("2048");
    _choBufferSize = A11y::addChoiceField(audioPage, audioGrid, "&Buffer Size (frames):", bufChoices);
    const int savedBuf = _conf ? _conf->getInt(ConfManager::SECTION_AUDIO, "buffer_size", 512) : 512;
    _choBufferSize->SetStringSelection(wxString::Format("%d", savedBuf));
    if (_choBufferSize->GetSelection() == wxNOT_FOUND)
        _choBufferSize->SetSelection(2);

    wxArrayString midiChoices;
    midiChoices.Add("(None)");
    if (_midiDevice != nullptr)
    {
        _midiPorts = _midiDevice->getMidiList();
        for (const auto &p : _midiPorts)
            midiChoices.Add(A11y::toWx(p.second));
    }
    _choMidiPort = A11y::addChoiceField(audioPage, audioGrid, "&MIDI Input Device:", midiChoices);
    const std::string savedMidi = _conf ? _conf->getString(ConfManager::SECTION_MIDI, "input", "none") : "none";
    int midiSel = 0;
    for (size_t i = 0; i < _midiPorts.size(); ++i)
    {
        if (_midiPorts[i].first == savedMidi || _midiPorts[i].second == savedMidi)
        {
            midiSel = static_cast<int>(i) + 1;
            break;
        }
    }
    _choMidiPort->SetSelection(midiSel);

    audioPage->SetSizer(audioGrid);
    notebook->AddPage(audioPage, "Audio & MIDI");

    // --- Tab 2: Synth & Accessibility ---
    auto * synthPage = new wxPanel(notebook, wxID_ANY);
    A11y::applySystemTheme(synthPage);
    auto * synthGrid = new wxFlexGridSizer(2, 8, 8);
    synthGrid->AddGrowableCol(1, 1);

    const double gain = _conf ? _conf->getDouble(ConfManager::SECTION_SOUND_ENGINE, "gain", 0.0) : 0.0;
    _spinMasterGain = A11y::addSpinDoubleField(synthPage, synthGrid, "Master &Gain (dB):", -48.0, 24.0, gain, 0.5, 1);

    const double refHz = _conf ? _conf->getInt(ConfManager::SECTION_SOUND_ENGINE, "reference_pitch", 4400) / 10.0 : 440.0;
    _spinRefPitch = A11y::addSpinDoubleField(synthPage, synthGrid, "Reference &Pitch A4 (Hz):", 400.0, 480.0, refHz, 0.5, 1);

    const int rev = _conf ? _conf->getInt(ConfManager::SECTION_SOUND_ENGINE, "rev_level", 0) : 0;
    _spinRevLevel = A11y::addSpinField(synthPage, synthGrid, "&Reverb Level (%):", 0, 100, rev);

    const int cho = _conf ? _conf->getInt(ConfManager::SECTION_SOUND_ENGINE, "cho_level", 0) : 0;
    _spinChoLevel = A11y::addSpinField(synthPage, synthGrid, "C&horus Level (%):", 0, 100, cho);

    wxArrayString midCChoices;
    midCChoices.Add("Yamaha (C3 = MIDI 60)");
    midCChoices.Add("Scientific (C4 = MIDI 60)");
    midCChoices.Add("FL Studio (C5 = MIDI 60)");
    _choMiddleC = A11y::addChoiceField(synthPage, synthGrid, "Middle &C Naming Convention:", midCChoices);
    const int midC = _conf ? std::clamp(_conf->getInt(ConfManager::SECTION_DISPLAY, "name_middle_c", 1), 0, 2) : 1;
    _choMiddleC->SetSelection(midC);

    const int oct = _conf ? _conf->getInt(ConfManager::SECTION_KEYBOARD, "octave_offset", 4) : 4;
    _spinOctave = A11y::addSpinField(synthPage, synthGrid, "Default QWERTY &Octave:", 0, 8, oct);

    _chkLoadAllSamples = new wxCheckBox(synthPage, wxID_ANY, "Pre&load all samples into RAM when opening SoundFonts");
    A11y::setAccessibleName(_chkLoadAllSamples, "Preload all samples into RAM when opening SoundFonts");
    _chkLoadAllSamples->SetValue(_conf ? _conf->getBool(ConfManager::SECTION_NONE, "load_all_samples", false) : false);
    synthGrid->AddSpacer(1);
    synthGrid->Add(_chkLoadAllSamples, 1, wxEXPAND);

    synthPage->SetSizer(synthGrid);
    notebook->AddPage(synthPage, "Synth & Accessibility");

    topSizer->Add(notebook, 1, wxALL | wxEXPAND, 10);
    topSizer->Add(CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, 10);
    SetSizerAndFit(topSizer);
    SetMinSize(wxSize(520, 420));
    CentreOnParent();
    _choAudioApi->SetFocus();

    _choAudioApi->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) {
        populateDevicesForSelectedApi();
    });
}

void SettingsDialog::populateDevicesForSelectedApi()
{
    _choAudioDev->Clear();
    const int apiSel = _choAudioApi->GetSelection();
    if (apiSel < 0 || apiSel >= static_cast<int>(_hosts.size()))
    {
        _choAudioDev->Append("(Default System Output)");
        _choAudioDev->SetSelection(0);
        return;
    }

    const auto &devs = _hosts[static_cast<size_t>(apiSel)].outputDevices;
    const std::string savedDev = _conf ? _conf->getString(ConfManager::SECTION_AUDIO, "device", "") : "";
    int defaultIdx = 0;
    for (size_t i = 0; i < devs.size(); ++i)
    {
        wxString label = A11y::toWx(devs[i].name);
        if (devs[i].isDefault)
            label += " (Default)";
        _choAudioDev->Append(label);
        if (devs[i].identifier == savedDev || devs[i].name == savedDev)
            defaultIdx = static_cast<int>(i);
        else if (savedDev.empty() && devs[i].isDefault)
            defaultIdx = static_cast<int>(i);
    }
    if (!devs.empty())
    {
        _choAudioDev->SetSelection(defaultIdx);
    }
    else
    {
        _choAudioDev->Append("(No audio output devices available)");
        _choAudioDev->SetSelection(0);
    }
}

bool SettingsDialog::applyChanges()
{
    if (_conf == nullptr)
        return false;

    _conf->beginBatch();
    const int apiSel = _choAudioApi->GetSelection();
    if (apiSel >= 0 && apiSel < static_cast<int>(_hosts.size()))
    {
        const auto &host = _hosts[static_cast<size_t>(apiSel)];
        _conf->setValue(ConfManager::SECTION_AUDIO, "api", host.apiName);
        const int devSel = _choAudioDev->GetSelection();
        if (devSel >= 0 && devSel < static_cast<int>(host.outputDevices.size()))
            _conf->setValue(ConfManager::SECTION_AUDIO, "device", host.outputDevices[static_cast<size_t>(devSel)].identifier);
    }

    long sr = 48000;
    _choSampleRate->GetStringSelection().ToLong(&sr);
    _conf->setValue(ConfManager::SECTION_AUDIO, "sample_rate", static_cast<int>(sr));

    long buf = 512;
    _choBufferSize->GetStringSelection().ToLong(&buf);
    _conf->setValue(ConfManager::SECTION_AUDIO, "buffer_size", static_cast<int>(buf));

    const int midiSel = _choMidiPort->GetSelection();
    if (midiSel <= 0 || midiSel - 1 >= static_cast<int>(_midiPorts.size()))
        _conf->setValue(ConfManager::SECTION_MIDI, "input", "none");
    else
        _conf->setValue(ConfManager::SECTION_MIDI, "input", _midiPorts[static_cast<size_t>(midiSel - 1)].first);

    _conf->setValue(ConfManager::SECTION_SOUND_ENGINE, "gain", _spinMasterGain->GetValue());
    _conf->setValue(ConfManager::SECTION_SOUND_ENGINE, "reference_pitch",
                    static_cast<int>(std::llround(_spinRefPitch->GetValue() * 10.0)));
    _conf->setValue(ConfManager::SECTION_SOUND_ENGINE, "rev_level", _spinRevLevel->GetValue());
    _conf->setValue(ConfManager::SECTION_SOUND_ENGINE, "cho_level", _spinChoLevel->GetValue());

    _conf->setValue(ConfManager::SECTION_DISPLAY, "name_middle_c", _choMiddleC->GetSelection());
    _conf->setValue(ConfManager::SECTION_KEYBOARD, "octave_offset", _spinOctave->GetValue());
    _conf->setValue(ConfManager::SECTION_NONE, "load_all_samples", _chkLoadAllSamples->GetValue());
    _conf->endBatch();
    return true;
}
