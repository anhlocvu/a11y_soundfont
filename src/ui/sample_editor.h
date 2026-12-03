/***************************************************************************
**  a11y_soundfont - Accessible Sample Editor & Non-Visual Analyzer Panel **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#ifndef SAMPLE_EDITOR_H
#define SAMPLE_EDITOR_H

#include "eltid.h"
#include <wx/spinctrl.h>
#include <wx/wx.h>
#include <functional>

class SoundfontManager;
class Synth;

/// Accessible sample metadata, loop point editor, non-visual acoustic readout, and quick DSP actions.
class SampleEditorPanel : public wxPanel
{
public:
    SampleEditorPanel(wxWindow * parent,
                      SoundfontManager * sm,
                      Synth * synth,
                      std::function<void(const wxString &)> onAnnounce,
                      std::function<void(const EltID &)> onAuditionStateChanged = nullptr,
                      std::function<void(const EltID &)> onSampleMetadataChanged = nullptr);

    void loadSample(const EltID &sampleId, const EltID &partnerId = EltID(elementUnknown));
    void refreshAuditionState(const EltID &activeId = EltID(elementUnknown));
    void focusPrimaryField();

private:
    enum class AuditionMode
    {
        None,
        Normal,
        LoopSeam
    };

    void applyEdits();
    void runAnalysis();
    void auditionSample(bool fromLoopSeam);
    void nudgeLoopStart(int delta);
    void nudgeLoopEnd(int delta);
    void runQuickTool(const std::string &toolId);

    SoundfontManager * _sm;
    Synth * _synth;
    std::function<void(const wxString &)> _onAnnounce;
    std::function<void(const EltID &)> _onAuditionStateChanged;
    std::function<void(const EltID &)> _onSampleMetadataChanged;
    EltID _sampleId;
    EltID _partnerSampleId;
    EltID _auditionSampleId;
    bool _isStereoGroup = false;
    std::string _loadedGroupBaseName;
    AuditionMode _auditionMode = AuditionMode::None;

    wxTextCtrl * _txtName = nullptr;
    wxSpinCtrl * _spinRate = nullptr;
    wxTextCtrl * _txtRootKey = nullptr;
    wxSpinCtrl * _spinFineTune = nullptr;
    wxChoice * _choSampleType = nullptr;
    wxSpinCtrl * _spinLoopStart = nullptr;
    wxSpinCtrl * _spinLoopEnd = nullptr;
    wxTextCtrl * _txtAnalysis = nullptr;

    wxButton * _btnApply = nullptr;
    wxButton * _btnAnalyze = nullptr;
    wxButton * _btnAudition = nullptr;
    wxButton * _btnAuditionLoop = nullptr;
    wxButton * _btnAutoLoop = nullptr;
    wxButton * _btnAutoTune = nullptr;
    wxButton * _btnTrim = nullptr;
    wxButton * _btnNormalize = nullptr;
};

#endif // SAMPLE_EDITOR_H
