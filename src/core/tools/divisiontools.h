#ifndef DIVISIONTOOLS_H
#define DIVISIONTOOLS_H

#include "itool.h"
#include <memory>
#include <vector>

namespace Tools
{

class ToolAutoDistribution : public ITool
{
public:
    std::string id() const override { return "auto_distribution"; }
    std::string name() const override { return "Auto key distribution"; }
    std::string category() const override { return "Instrument"; }
    std::string summary() const override { return "Automatically distributes key ranges across divisions by root key."; }
    bool isCompatible(const IdList &ids) const override { return ids.areAllWithType(elementInst); }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

class ToolCelesteTuning : public ITool
{
public:
    std::string id() const override { return "celeste_tuning"; }
    std::string name() const override { return "Celeste tuning"; }
    std::string category() const override { return "Instrument"; }
    std::string summary() const override { return "Detunes divisions in beats per second for celeste or chorus effect."; }
    std::vector<ToolParamDef> parameters() const override;
    bool isCompatible(const IdList &ids) const override { return ids.areAllWithType(elementInst); }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

class ToolChangeAttenuation : public ITool
{
public:
    std::string id() const override { return "change_attenuation"; }
    std::string name() const override { return "Change attenuation"; }
    std::string category() const override { return "Instrument"; }
    std::string summary() const override { return "Shifts initial attenuation in dB across selected instruments or presets."; }
    std::vector<ToolParamDef> parameters() const override;
    bool isCompatible(const IdList &ids) const override
    {
        return ids.areAllWithType(elementInst) || ids.areAllWithType(elementPrst);
    }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

class ToolTransposeInstrument : public ITool
{
public:
    std::string id() const override { return "transpose_instrument"; }
    std::string name() const override { return "Transpose instrument"; }
    std::string category() const override { return "Instrument"; }
    std::string summary() const override { return "Transposes root keys, fine/coarse tuning, and optionally key ranges."; }
    std::vector<ToolParamDef> parameters() const override;
    bool isCompatible(const IdList &ids) const override { return ids.areAllWithType(elementInst); }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

class ToolDuplicateByKey : public ITool
{
public:
    std::string id() const override { return "duplicate_by_key"; }
    std::string name() const override { return "Duplicate divisions per key"; }
    std::string category() const override { return "Instrument"; }
    std::string summary() const override { return "Splits multi-key divisions into single-key divisions preserving generators and modulators."; }
    bool isCompatible(const IdList &ids) const override
    {
        return ids.areAllWithType(elementInst) || ids.areAllWithType(elementPrst);
    }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

void registerDivisionTools(std::vector<std::unique_ptr<ITool>> &out);

} // namespace Tools

#endif // DIVISIONTOOLS_H
