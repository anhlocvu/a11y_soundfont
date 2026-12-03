/***************************************************************************
**  a11y_soundfont - Accessible Sample Editor & Non-Visual Analyzer Panel **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#include "sample_editor.h"
#include "a11y_helpers.h"
#include "keynamemanager.h"
#include "sampleutils.h"
#include "smpl.h"
#include "soundanalyzer.h"
#include "soundfont.h"
#include "soundfontmanager.h"
#include "soundfonts.h"
#include "synth.h"
#include "toolregistry.h"
#include "utils.h"
#include <wx/wrapsizer.h>
#include <algorithm>

SampleEditorPanel::SampleEditorPanel(wxWindow * parent,
                                     SoundfontManager * sm,
                                     Synth * synth,
                                     std::function<void(const wxString &)> onAnnounce,
                                     std::function<void(const EltID &)> onAuditionStateChanged,
                                     std::function<void(const EltID &)> onSampleMetadataChanged) :
    wxPanel(parent, wxID_ANY),
    _sm(sm),
    _synth(synth),
    _onAnnounce(std::move(onAnnounce)),
    _onAuditionStateChanged(std::move(onAuditionStateChanged)),
    _onSampleMetadataChanged(std::move(onSampleMetadataChanged)),
    _sampleId(elementUnknown),
    _partnerSampleId(elementUnknown),
    _auditionSampleId(elementUnknown)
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
    auto * actRow = new wxWrapSizer(wxHORIZONTAL);
    _btnApply = new wxButton(this, wxID_ANY, "&Apply Changes");
    A11y::setAccessibleName(_btnApply, "Apply Sample Changes");
    _btnAudition = new wxButton(this, wxID_ANY, "Aud&ition Sample");
    A11y::setAccessibleName(_btnAudition, "Audition Sample");
    _btnAuditionLoop = new wxButton(this, wxID_ANY, "Audition Loop Sea&m");
    A11y::setAccessibleName(_btnAuditionLoop, "Audition Loop Seam");
    _btnAnalyze = new wxButton(this, wxID_ANY, "Analy&ze Pitch && Levels");
    A11y::setAccessibleName(_btnAnalyze, "Analyze Pitch and Levels");
    actRow->Add(_btnApply, 0, wxRIGHT | wxBOTTOM, 6);
    actRow->Add(_btnAudition, 0, wxRIGHT | wxBOTTOM, 6);
    actRow->Add(_btnAuditionLoop, 0, wxRIGHT | wxBOTTOM, 6);
    actRow->Add(_btnAnalyze, 0, wxBOTTOM, 6);
    root->Add(actRow, 0, wxLEFT | wxRIGHT | wxEXPAND, 8);

    // Nudge and quick batch tools
    auto * nudgeRow = new wxWrapSizer(wxHORIZONTAL);
    auto * btnStartMinus = new wxButton(this, wxID_ANY, "Loop Start -1");
    A11y::setAccessibleName(btnStartMinus, "Decrease Loop Start by 1 frame");
    auto * btnStartPlus = new wxButton(this, wxID_ANY, "Loop Start +1");
    A11y::setAccessibleName(btnStartPlus, "Increase Loop Start by 1 frame");
    auto * btnEndMinus = new wxButton(this, wxID_ANY, "Loop End -1");
    A11y::setAccessibleName(btnEndMinus, "Decrease Loop End by 1 frame");
    auto * btnEndPlus = new wxButton(this, wxID_ANY, "Loop End +1");
    A11y::setAccessibleName(btnEndPlus, "Increase Loop End by 1 frame");
    _btnAutoLoop = new wxButton(this, wxID_ANY, "Auto-Loop");
    A11y::setAccessibleName(_btnAutoLoop, "Auto-Loop");
    _btnAutoTune = new wxButton(this, wxID_ANY, "Auto-Tune &Pitch");
    A11y::setAccessibleName(_btnAutoTune, "Auto-Tune Root Key and Pitch");
    _btnTrim = new wxButton(this, wxID_ANY, "Trim Silence");
    A11y::setAccessibleName(_btnTrim, "Trim Silence");
    _btnNormalize = new wxButton(this, wxID_ANY, "Normalize (-1 dBFS)");
    A11y::setAccessibleName(_btnNormalize, "Normalize (-1 dBFS)");

    nudgeRow->Add(btnStartMinus, 0, wxRIGHT | wxBOTTOM, 4);
    nudgeRow->Add(btnStartPlus, 0, wxRIGHT | wxBOTTOM, 4);
    nudgeRow->Add(btnEndMinus, 0, wxRIGHT | wxBOTTOM, 4);
    nudgeRow->Add(btnEndPlus, 0, wxRIGHT | wxBOTTOM, 8);
    nudgeRow->Add(_btnAutoLoop, 0, wxRIGHT | wxBOTTOM, 4);
    nudgeRow->Add(_btnAutoTune, 0, wxRIGHT | wxBOTTOM, 4);
    nudgeRow->Add(_btnTrim, 0, wxRIGHT | wxBOTTOM, 4);
    nudgeRow->Add(_btnNormalize, 0, wxBOTTOM, 4);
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
    _btnAutoTune->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { runQuickTool("auto_tune"); });
    _btnTrim->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { runQuickTool("trim"); });
    _btnNormalize->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { runQuickTool("change_volume"); });
}

void SampleEditorPanel::focusPrimaryField()
{
    if (_txtName != nullptr)
        _txtName->SetFocus();
}

void SampleEditorPanel::loadSample(const EltID &sampleId, const EltID &partnerId)
{
    if (sampleId != _auditionSampleId)
        _auditionMode = AuditionMode::None;
    _sampleId = sampleId;
    _partnerSampleId = partnerId;
    EltID partnerCopy = partnerId;
    _isStereoGroup = (partnerId.typeElement == elementSmpl && _sm != nullptr && _sm->isValid(partnerCopy) &&
                      partnerId != sampleId);
    _loadedGroupBaseName.clear();

    if (_sm == nullptr || !_sm->isValid(_sampleId))
        return;

    Sound * sound = _sm->getSound(_sampleId);
    Soundfont * sf = _sm->getSoundfonts()->getSoundfont(_sampleId.indexSf2);
    Smpl * smpl = sf ? sf->getSample(_sampleId.indexElt) : nullptr;
    if (sound == nullptr || smpl == nullptr)
        return;

    Sound * soundR = _isStereoGroup ? _sm->getSound(_partnerSampleId) : nullptr;
    Smpl * smplR = (_isStereoGroup && sf) ? sf->getSample(_partnerSampleId.indexElt) : nullptr;
    if (_isStereoGroup && (soundR == nullptr || smplR == nullptr))
    {
        _isStereoGroup = false;
        _partnerSampleId = EltID(elementUnknown);
    }

    const uint32_t lengthL = sound->getUInt32(champ_dwLength);
    const uint32_t length = _isStereoGroup ? std::min(lengthL, soundR->getUInt32(champ_dwLength)) : lengthL;
    const uint32_t rate = std::max<uint32_t>(8000, sound->getUInt32(champ_dwSampleRate));
    const uint32_t rootKey = std::clamp<uint32_t>(sound->getUInt32(champ_byOriginalPitch), 0, 127);
    const int32_t fineTune = std::clamp<int32_t>(sound->getInt32(champ_chPitchCorrection), -99, 99);
    const uint32_t loopStart = sound->getUInt32(champ_dwStartLoop);
    const uint32_t loopEnd = sound->getUInt32(champ_dwEndLoop);

    const std::string nameL = _sm->getQstr(_sampleId, champ_name);
    if (_isStereoGroup)
    {
        const std::string nameR = _sm->getQstr(_partnerSampleId, champ_name);
        _loadedGroupBaseName = SampleUtils::deriveStereoBaseName(nameL, nameR);
        if (_loadedGroupBaseName.empty())
            _loadedGroupBaseName = nameL;
        _txtName->SetValue(A11y::toWx(_loadedGroupBaseName));
    }
    else
    {
        _txtName->SetValue(A11y::toWx(nameL));
    }

    _spinRate->SetValue(static_cast<int>(rate));
    _txtRootKey->SetValue(A11y::toWx(KeyNameManager::getInstance()->getKeyName(rootKey) +
                                     " (" + std::to_string(rootKey) + ")"));
    _spinFineTune->SetValue(fineTune);

    if (_isStereoGroup)
    {
        if (_choSampleType->GetCount() < 5)
            _choSampleType->Append("Stereo Pair (Left + Right)");
        _choSampleType->SetSelection(4);
        _choSampleType->Disable();
    }
    else
    {
        if (_choSampleType->GetCount() > 4)
            _choSampleType->Delete(4);
        _choSampleType->Enable();
        int typeIdx = 0;
        if (smpl->_sfSampleType == leftSample || smpl->_sfSampleType == RomLeftSample)
            typeIdx = 1;
        else if (smpl->_sfSampleType == rightSample || smpl->_sfSampleType == RomRightSample)
            typeIdx = 2;
        else if (smpl->_sfSampleType == linkedSample || smpl->_sfSampleType == RomLinkedSample)
            typeIdx = 3;
        _choSampleType->SetSelection(typeIdx);
    }

    const int maxFrames = static_cast<int>(std::max<uint32_t>(1, length));
    _spinLoopStart->SetRange(0, maxFrames - 1);
    _spinLoopEnd->SetRange(0, maxFrames);
    _spinLoopStart->SetValue(static_cast<int>(std::min<uint32_t>(loopStart, length)));
    _spinLoopEnd->SetValue(static_cast<int>(std::min<uint32_t>(loopEnd, length)));

    const double durationSec = static_cast<double>(length) / static_cast<double>(rate);
    wxString summary;
    if (_isStereoGroup)
    {
        const float peakCombined = std::max(sound->getPeak(), soundR->getPeak());
        const bool mismatch = (sound->getUInt32(champ_dwSampleRate) != soundR->getUInt32(champ_dwSampleRate)) ||
                              (sound->getUInt32(champ_byOriginalPitch) != soundR->getUInt32(champ_byOriginalPitch)) ||
                              (sound->getInt32(champ_chPitchCorrection) != soundR->getInt32(champ_chPitchCorrection)) ||
                              (loopStart != soundR->getUInt32(champ_dwStartLoop)) ||
                              (loopEnd != soundR->getUInt32(champ_dwEndLoop));
        summary = wxString::Format(
            "Stereo Pair (L + R) | Length: %u samples (%.3f s) | Sample Rate: %u Hz | Peak Amplitude: %.3f\r\n"
            "%sEdits, Auto-Loop, Auto-Tune Pitch, Trim, and Normalize apply to both L and R channels together.",
            length, durationSec, rate, peakCombined,
            mismatch ? "Note: L and R differ in rate, pitch, or loop; Apply Changes synchronizes both.\r\n" : "");
    }
    else
    {
        summary = wxString::Format(
            "Length: %u samples (%.3f s) | Sample Rate: %u Hz | Peak Amplitude: %.3f\r\n"
            "Press 'Analyze Pitch & Levels' for pitch, loudness, and loop seam diagnostics.",
            length, durationSec, rate, sound->getPeak());
    }
    _txtAnalysis->SetValue(summary);
    refreshAuditionState(_auditionSampleId);
}

void SampleEditorPanel::refreshAuditionState(const EltID &activeId)
{
    const bool playing = (_synth != nullptr && _synth->isAuditionPlaying());
    if (!playing)
    {
        _auditionMode = AuditionMode::None;
        _auditionSampleId = EltID(elementUnknown);
    }
    else if (activeId.typeElement != elementUnknown)
    {
        _auditionSampleId = activeId;
    }

    const bool isCurrentSamplePlaying = playing && (_auditionSampleId == _sampleId);
    if (isCurrentSamplePlaying && _auditionMode == AuditionMode::Normal)
    {
        _btnAudition->SetLabel("Stop Aud&ition");
        A11y::setAccessibleName(_btnAudition, "Stop Sample Audition");
    }
    else
    {
        _btnAudition->SetLabel("Aud&ition Sample");
        A11y::setAccessibleName(_btnAudition, "Audition Sample");
    }

    if (isCurrentSamplePlaying && _auditionMode == AuditionMode::LoopSeam)
    {
        _btnAuditionLoop->SetLabel("Stop Loop Sea&m");
        A11y::setAccessibleName(_btnAuditionLoop, "Stop Loop Seam Audition");
    }
    else
    {
        _btnAuditionLoop->SetLabel("Audition Loop Sea&m");
        A11y::setAccessibleName(_btnAuditionLoop, "Audition Loop Seam");
    }
    Layout();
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

    auto applyCommonMetadata = [&](const EltID &targetId) {
        AttributeValue val{};
        val.dwValue = static_cast<uint32_t>(_spinRate->GetValue());
        _sm->set(targetId, champ_dwSampleRate, val);

        val = AttributeValue{};
        val.bValue = static_cast<uint8_t>(parsedKey);
        _sm->set(targetId, champ_byOriginalPitch, val);

        val = AttributeValue{};
        val.cValue = static_cast<int8_t>(_spinFineTune->GetValue());
        _sm->set(targetId, champ_chPitchCorrection, val);

        val = AttributeValue{};
        val.dwValue = startLoop;
        _sm->set(targetId, champ_dwStartLoop, val);

        val = AttributeValue{};
        val.dwValue = endLoop;
        _sm->set(targetId, champ_dwEndLoop, val);
    };

    if (_isStereoGroup && _sm->isValid(_partnerSampleId))
    {
        const std::string newBase = Utils::trim(A11y::toUtf8(_txtName->GetValue()));
        if (!newBase.empty() && newBase != _loadedGroupBaseName)
        {
            const std::string prefix = A11y::truncateUtf8(newBase, 18);
            const SFSampleLink leftType = _sm->get(_sampleId, champ_sfSampleType).sfLinkValue;
            const bool primaryIsRight = (leftType == rightSample || leftType == RomRightSample);
            _sm->set(_sampleId, champ_name, prefix + (primaryIsRight ? "_R" : "_L"));
            _sm->set(_partnerSampleId, champ_name, prefix + (primaryIsRight ? "_L" : "_R"));
        }
        applyCommonMetadata(_sampleId);
        applyCommonMetadata(_partnerSampleId);
        _sm->endEditing("sample_editor:apply");
        if (_onSampleMetadataChanged)
        {
            _onSampleMetadataChanged(_sampleId);
            _onSampleMetadataChanged(_partnerSampleId);
        }
        loadSample(_sampleId, _partnerSampleId);
        if (_onAnnounce)
            _onAnnounce("Stereo sample pair properties applied.");
        return;
    }

    _sm->set(_sampleId, champ_name, A11y::toUtf8(_txtName->GetValue()));
    applyCommonMetadata(_sampleId);

    static const SFSampleLink kTypes[4] = {monoSample, leftSample, rightSample, linkedSample};
    AttributeValue val{};
    val.sfLinkValue = kTypes[std::clamp(_choSampleType->GetSelection(), 0, 3)];
    _sm->set(_sampleId, champ_sfSampleType, val);

    _sm->endEditing("sample_editor:apply");
    if (_onSampleMetadataChanged)
        _onSampleMetadataChanged(_sampleId);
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
    if (_isStereoGroup && _sm->isValid(_partnerSampleId))
    {
        const std::vector<float> dataR = _sm->getDataFloat(_partnerSampleId);
        if (!dataR.empty())
            analyzer.setSecondChannel(dataR);
    }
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
        "%sDuration: %.3f s | Sample Rate: %u Hz | Frames: %zu\r\n"
        "Peak Level: %.2f dBFS | RMS Level: %.2f dBFS | Steady Loudness: %.2f LUFS\r\n"
        "Detected Pitch: %s (confidence %.0f%%)\r\n"
        "Attack Time: %.1f ms | Spectral Centroid: %.0f Hz | HNR: %.1f dB\r\n"
        "Loop Status: %s (Correlation %.3f, Seam Click %.1f dB)",
        _isStereoGroup ? "Stereo Pair Analysis (L + R)\r\n" : "",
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

    const AuditionMode targetMode = fromLoopSeam ? AuditionMode::LoopSeam : AuditionMode::Normal;
    if (_synth->isAuditionPlaying() && _auditionSampleId == _sampleId &&
        (_auditionMode == targetMode || _auditionMode == AuditionMode::None))
    {
        _synth->stop(true, true);
        _auditionMode = AuditionMode::None;
        _auditionSampleId = EltID(elementUnknown);
        refreshAuditionState();
        if (_onAuditionStateChanged)
            _onAuditionStateChanged(EltID(elementUnknown));
        if (_onAnnounce)
            _onAnnounce("Audition stopped.");
        return;
    }

    Sound * sound = _sm->getSound(_sampleId);
    const uint32_t loopStart = sound ? sound->getUInt32(champ_dwStartLoop) : 0;
    const uint32_t loopEnd = sound ? sound->getUInt32(champ_dwEndLoop) : 0;
    const bool hasLoop = (loopEnd > loopStart);

    _synth->stop(true, true);
    _synth->setStereo(_isStereoGroup);
    _synth->setLoopEnabled(hasLoop);
    _auditionMode = targetMode;
    _auditionSampleId = _sampleId;
    _synth->play(_sampleId, -1, -1, 100);
    refreshAuditionState(_sampleId);
    if (_onAuditionStateChanged)
        _onAuditionStateChanged(_sampleId);

    if (_onAnnounce)
    {
        if (fromLoopSeam)
            _onAnnounce(hasLoop ? wxString::Format("Auditioning looped seam (%u to %u).", loopStart, loopEnd)
                                : "No loop points set; auditioning unlooped sample.");
        else
            _onAnnounce(_isStereoGroup ? "Auditioning stereo sample." : "Auditioning sample.");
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
    if (_isStereoGroup && _sm->isValid(_partnerSampleId))
        _sm->set(_partnerSampleId, champ_dwStartLoop, val);
    _sm->endEditing("sample_editor:nudge_loop_start");
    if (_onSampleMetadataChanged)
    {
        _onSampleMetadataChanged(_sampleId);
        if (_isStereoGroup && _sm->isValid(_partnerSampleId))
            _onSampleMetadataChanged(_partnerSampleId);
    }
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
    if (_isStereoGroup && _sm->isValid(_partnerSampleId))
        _sm->set(_partnerSampleId, champ_dwEndLoop, val);
    _sm->endEditing("sample_editor:nudge_loop_end");
    if (_onSampleMetadataChanged)
    {
        _onSampleMetadataChanged(_sampleId);
        if (_isStereoGroup && _sm->isValid(_partnerSampleId))
            _onSampleMetadataChanged(_partnerSampleId);
    }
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
    if (_isStereoGroup && _sm->isValid(_partnerSampleId))
        ids.push_back(_partnerSampleId);

    ToolParamValues params = ToolParamValues::defaultsFrom(tool->parameters());
    if (toolId == "change_volume")
    {
        params.setChoice("mode", 0); // Normalize
        params.setDouble("value", 90.0);
    }

    if (_synth != nullptr)
        _synth->stopImmediate();
    if (_onAuditionStateChanged)
        _onAuditionStateChanged(EltID(elementUnknown));

    const ToolResult res = reg.runTool(toolId, _sm, ids, params, true);
    if (_onSampleMetadataChanged)
    {
        for (const EltID &id : ids)
            _onSampleMetadataChanged(id);
    }
    loadSample(_sampleId, _isStereoGroup ? _partnerSampleId : EltID(elementUnknown));
    if (_onAnnounce)
        _onAnnounce(A11y::toWx(res.message));
}
