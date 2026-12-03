/***************************************************************************
**  a11y_soundfont - Accessible Sample Editor & Non-Visual Analyzer Panel **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#include "sample_editor.h"
#include "a11y_helpers.h"
#include "keynamemanager.h"
#include "smpl.h"
#include "soundanalyzer.h"
#include "soundfont.h"
#include "soundfontmanager.h"
#include "soundfonts.h"
#include "synth.h"
#include "toolregistry.h"
#include <algorithm>

SampleEditorPanel::SampleEditorPanel(wxWindow * parent,
                                     SoundfontManager * sm,
                                     Synth * synth,
                                     std::function<void(const wxString &)> onAnnounce) :
    wxPanel(parent, wxID_ANY),
    _sm(sm),
    _synth(synth),
    _onAnnounce(std::move(onAnnounce)),
    _sampleId(elementUnknown)
{
    SetName("Sample Editor Pane");
    A11y::applySystemTheme(this);

    auto * root = new wxBoxSizer(wxVERTICAL);

    auto * grid = new wxFlexGridSizer(2, 6, 8);
    grid->AddGrowableCol(1, 1);

    _txtName = A11y::addTextField(this, grid, "Sample &Name:");
    _spinRate = A11y::addSpinField(this, grid, "Sample &Rate (Hz):", 8000, 192000, 44100);
    _txtRootKey = A11y::addTextField(this, grid, "Root &Key (e.g. C4 or 60):");
    _spinFineTune = A11y::addSpinField(this, grid, "Pitch &Correction (cents):", -99, 99, 0);

    wxArrayString typeChoices;
    typeChoices.Add("Mono");
    typeChoices.Add("Left");
    typeChoices.Add("Right");
    typeChoices.Add("Linked");
    _choSampleType = A11y::addChoiceField(this, grid, "Channel &Type:", typeChoices);

    _spinLoopStart = A11y::addSpinField(this, grid, "Loop &Start (frames):", 0, 2000000000, 0);
    _spinLoopEnd = A11y::addSpinField(this, grid, "Loop &End (frames):", 0, 2000000000, 0);

    root->Add(grid, 0, wxALL | wxEXPAND, 8);

    // Primary actions
    auto * actRow = new wxBoxSizer(wxHORIZONTAL);
    _btnApply = new wxButton(this, wxID_ANY, "&Apply Changes");
    A11y::setAccessibleName(_btnApply, "Apply Sample Changes");
    _btnAudition = new wxButton(this, wxID_ANY, "Aud&ition Sample");
    A11y::setAccessibleName(_btnAudition, "Audition Sample");
    _btnAuditionLoop = new wxButton(this, wxID_ANY, "Audition Loop Sea&m");
    A11y::setAccessibleName(_btnAuditionLoop, "Audition Loop Seam");
    _btnAnalyze = new wxButton(this, wxID_ANY, "Analy&ze Pitch && Levels");
    A11y::setAccessibleName(_btnAnalyze, "Analyze Pitch and Levels");
    actRow->Add(_btnApply, 0, wxRIGHT, 6);
    actRow->Add(_btnAudition, 0, wxRIGHT, 6);
    actRow->Add(_btnAuditionLoop, 0, wxRIGHT, 6);
    actRow->Add(_btnAnalyze, 0);
    root->Add(actRow, 0, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, 8);

    // Nudge and quick batch tools
    auto * nudgeRow = new wxBoxSizer(wxHORIZONTAL);
    auto * btnStartMinus = new wxButton(this, wxID_ANY, "Loop Start -1");
    A11y::setAccessibleName(btnStartMinus, "Decrease Loop Start by 1 frame");
    auto * btnStartPlus = new wxButton(this, wxID_ANY, "Loop Start +1");
    A11y::setAccessibleName(btnStartPlus, "Increase Loop Start by 1 frame");
    auto * btnEndMinus = new wxButton(this, wxID_ANY, "Loop End -1");
    A11y::setAccessibleName(btnEndMinus, "Decrease Loop End by 1 frame");
    auto * btnEndPlus = new wxButton(this, wxID_ANY, "Loop End +1");
    A11y::setAccessibleName(btnEndPlus, "Increase Loop End by 1 frame");
    _btnAutoLoop = new wxButton(this, wxID_ANY, "Auto-Loop");
    _btnTrim = new wxButton(this, wxID_ANY, "Trim Silence");
    _btnNormalize = new wxButton(this, wxID_ANY, "Normalize (-1 dBFS)");

    nudgeRow->Add(btnStartMinus, 0, wxRIGHT, 4);
    nudgeRow->Add(btnStartPlus, 0, wxRIGHT, 4);
    nudgeRow->Add(btnEndMinus, 0, wxRIGHT, 4);
    nudgeRow->Add(btnEndPlus, 0, wxRIGHT, 8);
    nudgeRow->Add(_btnAutoLoop, 0, wxRIGHT, 4);
    nudgeRow->Add(_btnTrim, 0, wxRIGHT, 4);
    nudgeRow->Add(_btnNormalize, 0);
    root->Add(nudgeRow, 0, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, 8);

    auto * analysisLbl = new wxStaticText(this, wxID_ANY, "Non-Visual Acoustic Read&out:");
    _txtAnalysis = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(-1, 140),
                                  wxTE_MULTILINE | wxTE_READONLY);
    A11y::setAccessibleName(_txtAnalysis, "Non-Visual Acoustic Analysis Readout");
    root->Add(analysisLbl, 0, wxLEFT | wxRIGHT | wxBOTTOM, 8);
    root->Add(_txtAnalysis, 1, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, 8);

    SetSizer(root);

    _btnApply->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { applyEdits(); });
    _btnAnalyze->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { runAnalysis(); });
    _btnAudition->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { auditionSample(false); });
    _btnAuditionLoop->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { auditionSample(true); });
    btnStartMinus->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { nudgeLoopStart(-1); });
    btnStartPlus->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { nudgeLoopStart(1); });
    btnEndMinus->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { nudgeLoopEnd(-1); });
    btnEndPlus->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { nudgeLoopEnd(1); });
    _btnAutoLoop->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { runQuickTool("auto_loop"); });
    _btnTrim->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { runQuickTool("trim"); });
    _btnNormalize->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { runQuickTool("change_volume"); });
}

void SampleEditorPanel::focusPrimaryField()
{
    if (_txtName != nullptr)
        _txtName->SetFocus();
}

void SampleEditorPanel::loadSample(const EltID &sampleId)
{
    _sampleId = sampleId;
    if (_sm == nullptr || !_sm->isValid(_sampleId))
        return;

    Sound * sound = _sm->getSound(_sampleId);
    Soundfont * sf = _sm->getSoundfonts()->getSoundfont(_sampleId.indexSf2);
    Smpl * smpl = sf ? sf->getSample(_sampleId.indexElt) : nullptr;
    if (sound == nullptr || smpl == nullptr)
        return;

    const uint32_t length = sound->getUInt32(champ_dwLength);
    const uint32_t rate = std::max<uint32_t>(8000, sound->getUInt32(champ_dwSampleRate));
    const uint32_t rootKey = std::clamp<uint32_t>(sound->getUInt32(champ_byOriginalPitch), 0, 127);
    const int32_t fineTune = std::clamp<int32_t>(sound->getInt32(champ_chPitchCorrection), -99, 99);
    const uint32_t loopStart = sound->getUInt32(champ_dwStartLoop);
    const uint32_t loopEnd = sound->getUInt32(champ_dwEndLoop);

    _txtName->SetValue(A11y::toWx(_sm->getQstr(_sampleId, champ_name)));
    _spinRate->SetValue(static_cast<int>(rate));
    _txtRootKey->SetValue(A11y::toWx(KeyNameManager::getInstance()->getKeyName(rootKey) +
                                     " (" + std::to_string(rootKey) + ")"));
    _spinFineTune->SetValue(fineTune);

    int typeIdx = 0;
    if (smpl->_sfSampleType == leftSample || smpl->_sfSampleType == RomLeftSample)
        typeIdx = 1;
    else if (smpl->_sfSampleType == rightSample || smpl->_sfSampleType == RomRightSample)
        typeIdx = 2;
    else if (smpl->_sfSampleType == linkedSample || smpl->_sfSampleType == RomLinkedSample)
        typeIdx = 3;
    _choSampleType->SetSelection(typeIdx);

    const int maxFrames = static_cast<int>(std::max<uint32_t>(1, length));
    _spinLoopStart->SetRange(0, maxFrames - 1);
    _spinLoopEnd->SetRange(0, maxFrames);
    _spinLoopStart->SetValue(static_cast<int>(std::min<uint32_t>(loopStart, length)));
    _spinLoopEnd->SetValue(static_cast<int>(std::min<uint32_t>(loopEnd, length)));

    const double durationSec = static_cast<double>(length) / static_cast<double>(rate);
    _txtAnalysis->SetValue(wxString::Format(
        "Length: %u samples (%.3f s) | Sample Rate: %u Hz | Peak Amplitude: %.3f\r\n"
        "Press 'Analyze Pitch & Levels' for pitch, loudness, and loop seam diagnostics.",
        length, durationSec, rate, sound->getPeak()));
}

void SampleEditorPanel::applyEdits()
{
    if (_sm == nullptr || !_sm->isValid(_sampleId))
        return;

    std::string rawRoot = A11y::toUtf8(_txtRootKey->GetValue());
    const size_t paren = rawRoot.find('(');
    if (paren != std::string::npos)
        rawRoot = rawRoot.substr(0, paren);
    const int parsedKey = KeyNameManager::getInstance()->getKeyNum(rawRoot, true);
    if (parsedKey < 0 || parsedKey > 127)
    {
        if (_onAnnounce)
            _onAnnounce("Invalid Root Key. Enter a note name like C4 or MIDI number 0 to 127.");
        _txtRootKey->SetFocus();
        return;
    }

    const uint32_t startLoop = static_cast<uint32_t>(std::max(0, _spinLoopStart->GetValue()));
    const uint32_t endLoop = static_cast<uint32_t>(std::max(0, _spinLoopEnd->GetValue()));
    if (endLoop != 0 && endLoop <= startLoop)
    {
        if (_onAnnounce)
            _onAnnounce("Loop End must be greater than Loop Start, or zero for unlooped.");
        _spinLoopEnd->SetFocus();
        return;
    }

    _sm->set(_sampleId, champ_name, A11y::toUtf8(_txtName->GetValue()));
    AttributeValue val{};
    val.dwValue = static_cast<uint32_t>(_spinRate->GetValue());
    _sm->set(_sampleId, champ_dwSampleRate, val);

    val = AttributeValue{};
    val.bValue = static_cast<uint8_t>(parsedKey);
    _sm->set(_sampleId, champ_byOriginalPitch, val);

    val = AttributeValue{};
    val.cValue = static_cast<int8_t>(_spinFineTune->GetValue());
    _sm->set(_sampleId, champ_chPitchCorrection, val);

    val = AttributeValue{};
    val.dwValue = startLoop;
    _sm->set(_sampleId, champ_dwStartLoop, val);

    val = AttributeValue{};
    val.dwValue = endLoop;
    _sm->set(_sampleId, champ_dwEndLoop, val);

    static const SFSampleLink kTypes[4] = {monoSample, leftSample, rightSample, linkedSample};
    val = AttributeValue{};
    val.sfLinkValue = kTypes[std::clamp(_choSampleType->GetSelection(), 0, 3)];
    _sm->set(_sampleId, champ_sfSampleType, val);

    _sm->endEditing("sample_editor:apply");
    loadSample(_sampleId);
    if (_onAnnounce)
        _onAnnounce("Sample properties applied.");
}

void SampleEditorPanel::runAnalysis()
{
    if (_sm == nullptr || !_sm->isValid(_sampleId))
        return;
    Sound * sound = _sm->getSound(_sampleId);
    if (sound == nullptr)
        return;

    const std::vector<float> data = _sm->getDataFloat(_sampleId);
    if (data.empty())
    {
        _txtAnalysis->SetValue("Sample contains no audio frames.");
        if (_onAnnounce)
            _onAnnounce("Sample contains no audio frames.");
        return;
    }

    const uint32_t rate = std::max<uint32_t>(8000, sound->getUInt32(champ_dwSampleRate));
    const uint32_t loopStart = sound->getUInt32(champ_dwStartLoop);
    const uint32_t loopEnd = sound->getUInt32(champ_dwEndLoop);
    SoundAnalyzer analyzer(data, rate, loopStart, loopEnd);
    const SoundAnalyzer::AnalysisSummary sum = analyzer.getSummary();
    const SoundAnalyzer::LoopReport loop = analyzer.getLoopReport();

    std::string pitchStr = "No clear pitch detected";
    if (sum.fundamentalHz > 0.0)
    {
        const double midiFloat = 69.0 + 12.0 * std::log2(sum.fundamentalHz / 440.0);
        const int midiNearest = std::clamp(static_cast<int>(std::llround(midiFloat)), 0, 127);
        const int cents = static_cast<int>(std::llround((midiFloat - midiNearest) * 100.0));
        pitchStr = KeyNameManager::getInstance()->getKeyName(midiNearest) +
                   " (" + std::to_string(static_cast<int>(std::llround(sum.fundamentalHz))) + " Hz, " +
                   (cents >= 0 ? "+" : "") + std::to_string(cents) + " cents)";
    }

    wxString report = wxString::Format(
        "Duration: %.3f s | Sample Rate: %u Hz | Frames: %zu\r\n"
        "Peak Level: %.2f dBFS | RMS Level: %.2f dBFS | Steady Loudness: %.2f LUFS\r\n"
        "Detected Pitch: %s (confidence %.0f%%)\r\n"
        "Attack Time: %.1f ms | Spectral Centroid: %.0f Hz | HNR: %.1f dB\r\n"
        "Loop Status: %s (Correlation %.3f, Seam Click %.1f dB)",
        sum.durationSeconds, rate, data.size(),
        sum.peakDbfs, sum.rmsDbfs, sum.steadyLufs,
        A11y::toWx(pitchStr), sum.pitchConfidence * 100.0,
        sum.attackMs, sum.spectralCentroidHz, sum.hnrDb,
        loop.looped ? wxString::Format("Looped %u-%u", loop.start, loop.end) : wxString("Unlooped"),
        loop.correlation, loop.clickScoreDb);

    _txtAnalysis->SetValue(report);
    if (_onAnnounce)
        _onAnnounce(wxString::Format("Analysis complete. %s, Peak %.1f dBFS.",
                                     A11y::toWx(pitchStr), sum.peakDbfs));
}

void SampleEditorPanel::auditionSample(bool fromLoopSeam)
{
    if (_synth == nullptr || _sm == nullptr || !_sm->isValid(_sampleId))
        return;

    Sound * sound = _sm->getSound(_sampleId);
    const uint32_t loopStart = sound ? sound->getUInt32(champ_dwStartLoop) : 0;
    const uint32_t loopEnd = sound ? sound->getUInt32(champ_dwEndLoop) : 0;
    const bool hasLoop = (loopEnd > loopStart);

    _synth->stop(true, true);
    _synth->setLoopEnabled(fromLoopSeam ? hasLoop : hasLoop);
    _synth->play(_sampleId, -1, -1, 100);
    if (_onAnnounce)
    {
        if (fromLoopSeam)
            _onAnnounce(hasLoop ? wxString::Format("Auditioning looped seam (%u to %u).", loopStart, loopEnd)
                                : "No loop points set; auditioning unlooped sample.");
        else
            _onAnnounce("Auditioning sample.");
    }
}

void SampleEditorPanel::nudgeLoopStart(int delta)
{
    if (_sm == nullptr || !_sm->isValid(_sampleId))
        return;
    const int loopEnd = _spinLoopEnd->GetValue();
    if (loopEnd <= 0)
    {
        if (_onAnnounce)
            _onAnnounce("Cannot adjust Loop Start while Loop End is 0 (sample is unlooped).");
        return;
    }
    const int next = std::clamp(_spinLoopStart->GetValue() + delta, 0, loopEnd - 1);
    _spinLoopStart->SetValue(next);
    AttributeValue val{};
    val.dwValue = static_cast<uint32_t>(next);
    _sm->set(_sampleId, champ_dwStartLoop, val);
    _sm->endEditing("sample_editor:nudge_loop_start");
    if (_synth != nullptr)
        _synth->setStartLoop(val.dwValue, true);
    if (_onAnnounce)
        _onAnnounce(wxString::Format("Loop Start: %d frames.", next));
}

void SampleEditorPanel::nudgeLoopEnd(int delta)
{
    if (_sm == nullptr || !_sm->isValid(_sampleId))
        return;
    const int minEnd = _spinLoopStart->GetValue() + 1;
    const int next = std::clamp(_spinLoopEnd->GetValue() + delta, minEnd, _spinLoopEnd->GetMax());
    _spinLoopEnd->SetValue(next);
    AttributeValue val{};
    val.dwValue = static_cast<uint32_t>(next);
    _sm->set(_sampleId, champ_dwEndLoop, val);
    _sm->endEditing("sample_editor:nudge_loop_end");
    if (_synth != nullptr)
        _synth->setEndLoop(val.dwValue, true);
    if (_onAnnounce)
        _onAnnounce(wxString::Format("Loop End: %d frames.", next));
}

void SampleEditorPanel::runQuickTool(const std::string &toolId)
{
    if (_sm == nullptr || !_sm->isValid(_sampleId))
        return;
    ToolRegistry reg;
    ITool * tool = reg.findById(toolId);
    if (tool == nullptr)
        return;

    IdList ids;
    ids.push_back(_sampleId);
    ToolParamValues params = ToolParamValues::defaultsFrom(tool->parameters());
    if (toolId == "change_volume")
    {
        params.setChoice("mode", 0); // Normalize
        params.setDouble("value", 90.0);
    }

    if (_synth != nullptr)
        _synth->stopImmediate();

    const ToolResult res = reg.runTool(toolId, _sm, ids, params, true);
    loadSample(_sampleId);
    if (_onAnnounce)
        _onAnnounce(A11y::toWx(res.message));
}
