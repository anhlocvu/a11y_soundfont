/***************************************************************************
**  a11y_soundfont - Pure C++17 batch tool interface                      **
**  Adapted from Polyphone (GPL-3.0)                                      **
***************************************************************************/

#ifndef ITOOL_H
#define ITOOL_H

#include "basetypes.h"
#include "toolparameter.h"
#include <string>
#include <vector>

class SoundfontManager;

struct ToolResult
{
    bool success = true;
    bool modified = false;
    std::string message; // Plain English confirmation, summary, or error for NVDA readout
};

class ITool
{
public:
    virtual ~ITool() = default;

    virtual std::string id() const = 0;
    virtual std::string name() const = 0;       // English menu item label
    virtual std::string category() const = 0;   // "Sample", "Instrument", "Preset", "SoundFont"
    virtual std::string summary() const = 0;    // Concise accessible description

    virtual std::vector<ToolParamDef> parameters() const { return {}; }
    virtual bool isCompatible(const IdList &ids) const = 0;
    virtual ToolResult run(SoundfontManager *sm, const IdList &ids, const ToolParamValues &params) = 0;
};

#endif // ITOOL_H
