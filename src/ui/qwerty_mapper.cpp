/***************************************************************************
**  a11y_soundfont - Live QWERTY piano audition mapper                    **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#include "qwerty_mapper.h"
#include "confmanager.h"
#include "synth.h"
#include <wx/combobox.h>
#include <wx/spinctrl.h>
#include <wx/textctrl.h>
#include <algorithm>
#include <cctype>

QwertyMapper::QwertyMapper(Synth * synth, ConfManager * conf) :
    _synth(synth),
    _conf(conf),
    _enabled(false),
    _baseOctave(4),
    _velocity(100),
    _currentTarget(elementUnknown)
{
    if (_conf != nullptr)
    {
        _baseOctave = std::clamp(_conf->getInt(ConfManager::SECTION_KEYBOARD, "octave_offset", 4), 0, 8);
        _velocity = std::clamp(_conf->getInt(ConfManager::SECTION_KEYBOARD, "velocity", 100), 1, 127);
    }
    refreshMapping();
}

void QwertyMapper::setAuditionEnabled(bool enabled)
{
    if (_enabled == enabled)
        return;
    _enabled = enabled;
    if (!_enabled)
        releaseAllQwertyNotes();
}

void QwertyMapper::setBaseOctave(int octave)
{
    _baseOctave = std::clamp(octave, 0, 8);
    if (_conf != nullptr)
        _conf->setValue(ConfManager::SECTION_KEYBOARD, "octave_offset", _baseOctave);
    refreshMapping();
}

void QwertyMapper::setVelocity(int velocity)
{
    _velocity = std::clamp(velocity, 1, 127);
    if (_conf != nullptr)
        _conf->setValue(ConfManager::SECTION_KEYBOARD, "velocity", _velocity);
}

void QwertyMapper::refreshMapping()
{
    if (_conf != nullptr)
        _mapping = _conf->getMapping(_baseOctave);
}

bool QwertyMapper::isTextInputFocused(wxWindow * focusedWindow)
{
    if (focusedWindow == nullptr)
        return false;
    return dynamic_cast<wxTextCtrl *>(focusedWindow) != nullptr
        || dynamic_cast<wxSpinCtrl *>(focusedWindow) != nullptr
        || dynamic_cast<wxSpinCtrlDouble *>(focusedWindow) != nullptr
        || dynamic_cast<wxComboBox *>(focusedWindow) != nullptr
        || dynamic_cast<wxChoice *>(focusedWindow) != nullptr;
}

std::string QwertyMapper::keyCodeToName(int keyCode)
{
    if (keyCode >= 'a' && keyCode <= 'z')
        keyCode = std::toupper(keyCode);
    if ((keyCode >= 'A' && keyCode <= 'Z') || (keyCode >= '0' && keyCode <= '9'))
        return std::string(1, static_cast<char>(keyCode));
    return {};
}

bool QwertyMapper::handleKeyDown(wxKeyEvent &event, wxWindow * focusedWindow)
{
    if (!_enabled || _synth == nullptr)
        return false;
    if (event.HasAnyModifiers() || isTextInputFocused(focusedWindow))
        return false;

    const int code = event.GetKeyCode();
    if (_activeKeyToNote.count(code) > 0)
        return true; // Suppress key repeat retrigger

    const std::string keyName = keyCodeToName(code);
    if (keyName.empty())
        return false;

    auto it = _mapping.find(keyName);
    if (it == _mapping.end())
        return false;

    if (_currentTarget.indexSf2 < 0 ||
        (_currentTarget.typeElement != elementSmpl &&
         _currentTarget.typeElement != elementInst &&
         _currentTarget.typeElement != elementInstSmpl &&
         _currentTarget.typeElement != elementPrst &&
         _currentTarget.typeElement != elementPrstInst))
    {
        return false;
    }

    const int midiNote = std::clamp(it->second, 0, 127);
    const int playKey = (_currentTarget.typeElement == elementSmpl) ? -1 : midiNote;
    _synth->play(_currentTarget, -1, playKey, _velocity);
    _activeKeyToNote[code] = playKey;
    return true;
}

bool QwertyMapper::handleKeyUp(wxKeyEvent &event)
{
    if (_synth == nullptr)
        return false;

    const int code = event.GetKeyCode();
    auto it = _activeKeyToNote.find(code);
    if (it == _activeKeyToNote.end())
        return false;

    _synth->releaseVoices(-1, -1, -1, it->second, false);
    _activeKeyToNote.erase(it);
    return true;
}

void QwertyMapper::releaseAllQwertyNotes()
{
    if (_synth != nullptr)
    {
        for (const auto &kv : _activeKeyToNote)
            _synth->releaseVoices(-1, -1, -1, kv.second, false);
    }
    _activeKeyToNote.clear();
}
