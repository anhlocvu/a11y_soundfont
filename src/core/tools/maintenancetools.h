#ifndef MAINTENANCETOOLS_H
#define MAINTENANCETOOLS_H

#include "itool.h"
#include <memory>
#include <vector>

namespace Tools
{

class ToolCleanUnused : public ITool
{
public:
    std::string id() const override { return "clean_unused"; }
    std::string name() const override { return "Remove unused elements"; }
    std::string category() const override { return "SoundFont"; }
    std::string summary() const override { return "Deletes instruments not referenced by presets and samples not referenced by instruments."; }
    bool isCompatible(const IdList &ids) const override { return ids.areAllWithType(elementSf2); }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

class ToolRemoveModulators : public ITool
{
public:
    std::string id() const override { return "remove_modulators"; }
    std::string name() const override { return "Remove modulators"; }
    std::string category() const override { return "SoundFont"; }
    std::string summary() const override { return "Removes custom modulators from selected SoundFonts, instruments, or presets."; }
    bool isCompatible(const IdList &ids) const override
    {
        return ids.areAllWithType(elementSf2) || ids.areAllWithType(elementInst) || ids.areAllWithType(elementPrst);
    }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

class ToolPresetList : public ITool
{
public:
    std::string id() const override { return "preset_list"; }
    std::string name() const override { return "List presets"; }
    std::string category() const override { return "SoundFont"; }
    std::string summary() const override { return "Produces a bank-and-program sorted list of all presets in the SoundFont."; }
    std::vector<ToolParamDef> parameters() const override;
    bool isCompatible(const IdList &ids) const override { return ids.areAllWithType(elementSf2); }
    ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) override;
};

void registerMaintenanceTools(std::vector<std::unique_ptr<ITool>> &out);

} // namespace Tools

#endif // MAINTENANCETOOLS_H
