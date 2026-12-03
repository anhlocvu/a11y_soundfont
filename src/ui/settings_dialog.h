/***************************************************************************
**  a11y_soundfont - Accessible Audio/MIDI/Synth/A11y Settings Dialog     **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#ifndef SETTINGS_DIALOG_H
#define SETTINGS_DIALOG_H

#include "audiodevice.h"
#include <wx/spinctrl.h>
#include <wx/wx.h>
#include <utility>
#include <vector>

class ConfManager;
class MidiDevice;

/// Accessible settings dialog with preceding labels for audio, MIDI, synth effects, and naming.
class SettingsDialog : public wxDialog
{
public:
    SettingsDialog(wxWindow * parent,
                   ConfManager * conf,
                   AudioDevice * audioDevice,
                   MidiDevice * midiDevice);

    bool applyChanges();

private:
    void populateDevicesForSelectedApi();

    ConfManager * _conf;
    AudioDevice * _audioDevice;
    MidiDevice * _midiDevice;

    std::vector<AudioDevice::HostInfo> _hosts;
    std::vector<std::pair<std::string, std::string>> _midiPorts;

    wxChoice * _choAudioApi = nullptr;
    wxChoice * _choAudioDev = nullptr;
    wxChoice * _choSampleRate = nullptr;
    wxChoice * _choBufferSize = nullptr;
    wxChoice * _choMidiPort = nullptr;

    wxSpinCtrlDouble * _spinMasterGain = nullptr;
    wxSpinCtrlDouble * _spinRefPitch = nullptr;
    wxSpinCtrl * _spinRevLevel = nullptr;
    wxSpinCtrl * _spinChoLevel = nullptr;

    wxChoice * _choMiddleC = nullptr;
    wxSpinCtrl * _spinOctave = nullptr;
    wxCheckBox * _chkLoadAllSamples = nullptr;
};

#endif // SETTINGS_DIALOG_H
