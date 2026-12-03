#ifndef TOOLREGISTRY_H
#define TOOLREGISTRY_H

#include "itool.h"
#include <memory>
#include <string>
#include <vector>

class ToolRegistry
{
public:
    ToolRegistry();

    const std::vector<std::unique_ptr<ITool>> &allTools() const { return _tools; }
    std::vector<ITool *> toolsForSelection(const IdList &ids) const;
    ITool *findById(const std::string &toolId) const;

    ToolResult runTool(const std::string &toolId,
                       SoundfontManager *sm,
                       const IdList &ids,
                       const ToolParamValues &params,
                       bool commitUndo = true) const;

private:
    std::vector<std::unique_ptr<ITool>> _tools;
};

#endif // TOOLREGISTRY_H
