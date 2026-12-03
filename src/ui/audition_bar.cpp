/***************************************************************************
**  a11y_soundfont - Accessible Audition & Quick Controls Bar             **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#include "audition_bar.h"
#include "a11y_helpers.h"
#include <wx/weakref.h>
#include <wx/wrapsizer.h>
#include <algorithm>

AuditionBar::AuditionBar(wxWindow * parent,
                         int initialOctave,
                         int initialVelocity,
                         std::function<void(bool)> onToggleQwerty,
                         std::function<void(int)> onOctaveChanged,
                         std::function<void(int)> onVelocityChanged,
                         std::function<void()> onPlayReference,
                         std::function<void()> onPanic,
                         std::function<void(bool)> onToggleCalibration) :
    wxPanel(parent, wxID_ANY),
    _onToggleQwerty(std::move(onToggleQwerty)),
    _onOctaveChanged(std::move(onOctaveChanged)),
    _onVelocityChanged(std::move(onVelocityChanged)),
    _onPlayReference(std::move(onPlayReference)),
    _onPanic(std::move(onPanic)),
    _onToggleCalibration(std::move(onToggleCalibration))
{
    SetName("Audition Bar");
    A11y::applySystemTheme(this);

    auto * row = new wxWrapSizer(wxHORIZONTAL);

    _chkQwerty = new wxCheckBox(this, wxID_ANY, "Live &QWERTY Piano (F8)");
    A11y::setAccessibleName(_chkQwerty, "Live QWERTY Piano (F8)");
    row->Add(_chkQwerty, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);

    auto * octLbl = new wxStaticText(this, wxID_ANY, "&Octave:");
    _spinOctave = new wxSpinCtrl(this, wxID_ANY, wxString::Format("%d", initialOctave),
                                 wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS,
                                 0, 8, std::clamp(initialOctave, 0, 8));
    A11y::setAccessibleName(_spinOctave, "Octave");
    row->Add(octLbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
    row->Add(_spinOctave, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);

    auto * velLbl = new wxStaticText(this, wxID_ANY, "&Velocity:");
    _spinVelocity = new wxSpinCtrl(this, wxID_ANY, wxString::Format("%d", initialVelocity),
                                   wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS,
                                   1, 127, std::clamp(initialVelocity, 1, 127));
    A11y::setAccessibleName(_spinVelocity, "Velocity");
    row->Add(velLbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
    row->Add(_spinVelocity, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);

    _btnPlayRef = new wxButton(this, wxID_ANY, "Play &Reference Note (F9)");
    A11y::setAccessibleName(_btnPlayRef, "Play Reference Note (F9)");
    row->Add(_btnPlayRef, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);

    _btnPanic = new wxButton(this, wxID_ANY, "&Panic: Stop All Notes (F12)");
    A11y::setAccessibleName(_btnPanic, "Panic Stop All Notes (F12)");
    row->Add(_btnPanic, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);

    _btnCalib = new wxToggleButton(this, wxID_ANY, "Ca&libration Tone (A4)");
    A11y::setAccessibleName(_btnCalib, "Calibration Tone A4");
    row->Add(_btnCalib, 0, wxALIGN_CENTER_VERTICAL);

    auto * outer = new wxBoxSizer(wxVERTICAL);
    outer->Add(row, 1, wxALL | wxEXPAND, 6);
    SetSizer(outer);
    const int minRowH = std::max(_btnPlayRef->GetBestSize().GetHeight(),
                                 _spinOctave->GetBestSize().GetHeight()) + 14;
    SetMinSize(wxSize(-1, minRowH));

    Bind(wxEVT_SIZE, [this, row](wxSizeEvent &ev) {
        ev.Skip();
        const int availW = ev.GetSize().GetWidth() - 12;
        if (availW > 0 && row->InformFirstDirection(wxHORIZONTAL, availW, -1))
        {
            const int neededH = row->CalcMin().GetHeight() + 12;
            if (neededH > 0 && GetMinSize().GetHeight() != neededH)
            {
                SetMinSize(wxSize(-1, neededH));
                if (wxWindow * parent = GetParent())
                {
                    wxWeakRef<wxWindow> weakParent(parent);
                    CallAfter([weakParent]() {
                        if (weakParent != nullptr)
                            weakParent->Layout();
                    });
                }
            }
        }
    });

    _chkQwerty->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent &) {
        if (_onToggleQwerty)
            _onToggleQwerty(_chkQwerty->GetValue());
    });
    _spinOctave->Bind(wxEVT_SPINCTRL, [this](wxSpinEvent &) {
        if (_onOctaveChanged)
            _onOctaveChanged(_spinOctave->GetValue());
    });
    _spinVelocity->Bind(wxEVT_SPINCTRL, [this](wxSpinEvent &) {
        if (_onVelocityChanged)
            _onVelocityChanged(_spinVelocity->GetValue());
    });
    _btnPlayRef->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
        if (_onPlayReference)
            _onPlayReference();
    });
    _btnPanic->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
        if (_onPanic)
            _onPanic();
    });
    _btnCalib->Bind(wxEVT_TOGGLEBUTTON, [this](wxCommandEvent &) {
        if (_onToggleCalibration)
            _onToggleCalibration(_btnCalib->GetValue());
    });
}

void AuditionBar::setQwertyEnabled(bool enabled)
{
    if (_chkQwerty != nullptr)
        _chkQwerty->SetValue(enabled);
}

void AuditionBar::setOctave(int octave)
{
    if (_spinOctave != nullptr)
        _spinOctave->SetValue(std::clamp(octave, 0, 8));
}

void AuditionBar::setVelocity(int velocity)
{
    if (_spinVelocity != nullptr)
        _spinVelocity->SetValue(std::clamp(velocity, 1, 127));
}

void AuditionBar::setReferencePlaying(bool playing)
{
    if (_btnPlayRef == nullptr)
        return;
    if (playing)
    {
        _btnPlayRef->SetLabel("Stop &Reference Note (F9)");
        A11y::setAccessibleName(_btnPlayRef, "Stop Reference Note (F9)");
    }
    else
    {
        _btnPlayRef->SetLabel("Play &Reference Note (F9)");
        A11y::setAccessibleName(_btnPlayRef, "Play Reference Note (F9)");
    }
    Layout();
}

void AuditionBar::focusPrimaryControl()
{
    if (_chkQwerty != nullptr)
        _chkQwerty->SetFocus();
}
