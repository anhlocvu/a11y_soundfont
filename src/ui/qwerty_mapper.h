/***************************************************************************
**  a11y_soundfont - Live QWERTY piano audition mapper                    **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#ifndef QWERTY_MAPPER_H
#define QWERTY_MAPPER_H

#include "eltid.h"
#include <wx/wx.h>
#include <map>
#include <string>

class Synth;
class ConfManager;

/// Maps keyboard key-down/key-up events to Synth notes when QWERTY Audition Mode is active.
class QwertyMapper
{
public:
    QwertyMapper(Synth * synth, ConfManager * conf);

    void setAuditionEnabled(bool enabled);
    bool isAuditionEnabled() const { return _enabled; }

    void setBaseOctave(int octave);
    int baseOctave() const { return _baseOctave; }

    void setVelocity(int velocity);
    int velocity() const { return _velocity; }

    void setCurrentTarget(const EltID &id) { _currentTarget = id; }
    EltID currentTarget() const { return _currentTarget; }

    void refreshMapping();

    /// Returns true if the key event was consumed as a musical note.
    bool handleKeyDown(wxKeyEvent &event, wxWindow * focusedWindow);
    bool handleKeyUp(wxKeyEvent &event);
    void releaseAllQwertyNotes();

private:
    static std::string keyCodeToName(int keyCode);
    static bool isTextInputFocused(wxWindow * focusedWindow);

    Synth * _synth;
    ConfManager * _conf;
    bool _enabled;
    int _baseOctave;
    int _velocity;
    EltID _currentTarget;
    std::map<std::string, int> _mapping;
    std::map<int, int> _activeKeyToNote; // wxKeyCode -> MIDI note
};

#endif // QWERTY_MAPPER_H
