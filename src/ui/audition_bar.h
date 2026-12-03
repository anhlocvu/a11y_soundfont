/***************************************************************************
**  a11y_soundfont - Accessible Audition & Quick Controls Bar             **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#ifndef AUDITION_BAR_H
#define AUDITION_BAR_H

#include <wx/spinctrl.h>
#include <wx/tglbtn.h>
#include <wx/wx.h>
#include <functional>

/// Bottom audition panel: QWERTY piano toggle, Octave, Velocity, Play Reference, Panic, Calibration.
class AuditionBar : public wxPanel
{
public:
    AuditionBar(wxWindow * parent,
                int initialOctave,
                int initialVelocity,
                std::function<void(bool)> onToggleQwerty,
                std::function<void(int)> onOctaveChanged,
                std::function<void(int)> onVelocityChanged,
                std::function<void()> onPlayReference,
                std::function<void()> onPanic,
                std::function<void(bool)> onToggleCalibration);

    void setQwertyEnabled(bool enabled);
    void setOctave(int octave);
    void setVelocity(int velocity);
    void setReferencePlaying(bool playing);
    void focusPrimaryControl();

private:
    wxCheckBox * _chkQwerty = nullptr;
    wxSpinCtrl * _spinOctave = nullptr;
    wxSpinCtrl * _spinVelocity = nullptr;
    wxButton * _btnPlayRef = nullptr;
    wxButton * _btnPanic = nullptr;
    wxToggleButton * _btnCalib = nullptr;

    std::function<void(bool)> _onToggleQwerty;
    std::function<void(int)> _onOctaveChanged;
    std::function<void(int)> _onVelocityChanged;
    std::function<void()> _onPlayReference;
    std::function<void()> _onPanic;
    std::function<void(bool)> _onToggleCalibration;
};

#endif // AUDITION_BAR_H
