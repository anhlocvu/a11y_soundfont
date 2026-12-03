#ifndef SAMPLETOOLS_H
#define SAMPLETOOLS_H

#include "itool.h"
#include <memory>
#include <vector>

namespace Tools
{

// Helper shared by stereo-aware sample tools to include linked channels when selected.
IdList expandLinkedSamples(SoundfontManager *sm, const IdList &selectedSamples);

class ToolAutoLoop : public ITool
{
public:
    std::string id() const override { return "auto_loop"; }
    std::string name() const override { return "Auto loop"; }
    std::string category() const override { return "Sample"; }
    std::string summary() const override { return "Automatically finds seamless loop start and end points."; }
    bool isCompatible(const IdList &ids) const override { return ids.areAllWithType(elementSmpl); }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

class ToolAutoTune : public ITool
{
public:
    std::string id() const override { return "auto_tune"; }
    std::string name() const override { return "Auto-tune pitch"; }
    std::string category() const override { return "Sample"; }
    std::string summary() const override { return "Detects fundamental pitch and sets root key and pitch correction (cents)."; }
    bool isCompatible(const IdList &ids) const override { return ids.areAllWithType(elementSmpl); }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

class ToolTrim : public ITool
{
public:
    std::string id() const override { return "trim"; }
    std::string name() const override { return "Trim silence"; }
    std::string category() const override { return "Sample"; }
    std::string summary() const override { return "Trims leading silence and trailing audio past the end or loop."; }
    std::vector<ToolParamDef> parameters() const override;
    bool isCompatible(const IdList &ids) const override { return ids.areAllWithType(elementSmpl); }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

class ToolChangeVolume : public ITool
{
public:
    std::string id() const override { return "change_volume"; }
    std::string name() const override { return "Change volume"; }
    std::string category() const override { return "Sample"; }
    std::string summary() const override { return "Adjusts gain in dB, multiplies by a factor, or normalizes peak level."; }
    std::vector<ToolParamDef> parameters() const override;
    bool isCompatible(const IdList &ids) const override { return ids.areAllWithType(elementSmpl); }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

class ToolLoopCrossfade : public ITool
{
public:
    std::string id() const override { return "loop_crossfade"; }
    std::string name() const override { return "Loop crossfade"; }
    std::string category() const override { return "Sample"; }
    std::string summary() const override { return "Applies a crossfade before the loop end to smooth the loop seam."; }
    std::vector<ToolParamDef> parameters() const override;
    bool isCompatible(const IdList &ids) const override { return ids.areAllWithType(elementSmpl); }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

class ToolTransposeSample : public ITool
{
public:
    std::string id() const override { return "transpose_sample"; }
    std::string name() const override { return "Transpose sample"; }
    std::string category() const override { return "Sample"; }
    std::string summary() const override { return "Resamples audio by a semitone offset and updates pitch metadata and loop points."; }
    std::vector<ToolParamDef> parameters() const override;
    bool isCompatible(const IdList &ids) const override { return ids.areAllWithType(elementSmpl); }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

class ToolBalanceAdjustment : public ITool
{
public:
    std::string id() const override { return "balance_adjustment"; }
    std::string name() const override { return "Balance stereo channels"; }
    std::string category() const override { return "Sample"; }
    std::string summary() const override { return "Matches RMS loudness between linked left and right samples."; }
    bool isCompatible(const IdList &ids) const override { return ids.areAllWithType(elementSmpl); }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

class ToolFrequencyFilter : public ITool
{
public:
    std::string id() const override { return "frequency_filter"; }
    std::string name() const override { return "Frequency filter"; }
    std::string category() const override { return "Sample"; }
    std::string summary() const override { return "Applies a brick-wall high-pass or low-pass frequency filter."; }
    std::vector<ToolParamDef> parameters() const override;
    bool isCompatible(const IdList &ids) const override { return ids.areAllWithType(elementSmpl); }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

class ToolMonoConversion : public ITool
{
public:
    std::string id() const override { return "mono_conversion"; }
    std::string name() const override { return "Convert stereo to mono"; }
    std::string category() const override { return "Sample"; }
    std::string summary() const override { return "Downmixes or extracts one channel from linked stereo samples and updates instruments."; }
    std::vector<ToolParamDef> parameters() const override;
    bool isCompatible(const IdList &ids) const override { return ids.areAllWithType(elementSmpl); }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

class ToolLinkStereo : public ITool
{
public:
    std::string id() const override { return "link_stereo"; }
    std::string name() const override { return "Link stereo samples"; }
    std::string category() const override { return "Sample"; }
    std::string summary() const override { return "Pairs selected L/R samples into stereo links by name."; }
    bool isCompatible(const IdList &ids) const override { return ids.areAllWithType(elementSmpl); }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

class ToolUnlinkStereo : public ITool
{
public:
    std::string id() const override { return "unlink_stereo"; }
    std::string name() const override { return "Unlink stereo samples"; }
    std::string category() const override { return "Sample"; }
    std::string summary() const override { return "Separates linked stereo samples into independent mono samples."; }
    bool isCompatible(const IdList &ids) const override { return ids.areAllWithType(elementSmpl); }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

void registerSampleTools(std::vector<std::unique_ptr<ITool>> &out);

} // namespace Tools

#endif // SAMPLETOOLS_H
