/***************************************************************************
**  a11y_soundfont - Tool Registry                                        **
**  Adapted from Polyphone (GPL-3.0)                                      **
***************************************************************************/

#include "toolregistry.h"
#include "sampletools.h"
#include "divisiontools.h"
#include "maintenancetools.h"
#include "soundfontmanager.h"

ToolRegistry::ToolRegistry()
{
    Tools::registerSampleTools(_tools);
    Tools::registerDivisionTools(_tools);
    Tools::registerMaintenanceTools(_tools);
}

std::vector<ITool *> ToolRegistry::toolsForSelection(const IdList &ids) const
{
    std::vector<ITool *> compatible;
    for (const auto &tool : _tools)
    {
        if (tool->isCompatible(ids))
            compatible.push_back(tool.get());
    }
    return compatible;
}

ITool *ToolRegistry::findById(const std::string &toolId) const
{
    for (const auto &tool : _tools)
    {
        if (tool->id() == toolId)
            return tool.get();
    }
    return nullptr;
}

ToolResult ToolRegistry::runTool(const std::string &toolId,
                                 SoundfontManager *sm,
                                 const IdList &ids,
                                 const ToolParamValues &params,
                                 bool commitUndo) const
{
    ITool *tool = findById(toolId);
    if (!tool)
        return {false, false, "Unknown tool: " + toolId};

    if (!tool->isCompatible(ids))
        return {false, false, "Tool \"" + tool->name() + "\" cannot run on the current selection."};

    ToolResult res = tool->run(sm, ids, params);
    if (commitUndo && res.modified && sm)
        sm->endEditing("tool:" + tool->id());
    return res;
}
