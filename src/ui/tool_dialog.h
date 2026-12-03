/***************************************************************************
**  a11y_soundfont - Dynamic accessible dialog for ITool descriptors      **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#ifndef TOOL_DIALOG_H
#define TOOL_DIALOG_H

#include "itool.h"
#include <wx/spinctrl.h>
#include <wx/wx.h>
#include <vector>

/// Dynamically generates an accessible wxDialog with preceding labels from ToolParamDef.
class ToolDialog : public wxDialog
{
public:
    ToolDialog(wxWindow * parent, const ITool * tool);

    ToolParamValues getValues() const;

private:
    struct ParamBinding
    {
        ToolParamDef def;
        wxCheckBox * check = nullptr;
        wxSpinCtrl * spinInt = nullptr;
        wxSpinCtrlDouble * spinDouble = nullptr;
        wxChoice * choice = nullptr;
    };

    std::vector<ParamBinding> _bindings;
};

#endif // TOOL_DIALOG_H
