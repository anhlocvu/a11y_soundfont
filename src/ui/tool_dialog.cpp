/***************************************************************************
**  a11y_soundfont - Dynamic accessible dialog for ITool descriptors      **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#include "tool_dialog.h"
#include "a11y_helpers.h"
#include <algorithm>
#include <cmath>

ToolDialog::ToolDialog(wxWindow * parent, const ITool * tool) :
    wxDialog(parent, wxID_ANY, A11y::toWx(tool->name()),
             wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
{
    A11y::applySystemTheme(this);
    A11y::installSysColourHandler(this);
    auto * mainSizer = new wxBoxSizer(wxVERTICAL);

    auto * summaryCtrl = new wxTextCtrl(
        this, wxID_ANY, A11y::toWx(tool->summary()),
        wxDefaultPosition, wxSize(420, 56),
        wxTE_MULTILINE | wxTE_READONLY | wxBORDER_NONE);
    A11y::setAccessibleName(summaryCtrl, "Tool Description");
    summaryCtrl->Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent &ev) {
        if (ev.GetKeyCode() == WXK_RETURN && !ev.HasAnyModifiers())
        {
            EndModal(wxID_OK);
            return;
        }
        ev.Skip();
    });
    mainSizer->Add(summaryCtrl, 0, wxALL | wxEXPAND, 10);

    wxWindow * firstParamCtrl = nullptr;
    const auto defs = tool->parameters();
    if (!defs.empty())
    {
        auto * grid = new wxFlexGridSizer(2, 8, 8);
        grid->AddGrowableCol(1, 1);

        for (const ToolParamDef &def : defs)
        {
            ParamBinding b;
            b.def = def;
            const wxString labelText = A11y::toWx(def.label) + ":";
            const wxString tip = A11y::toWx(def.description);
            wxWindow * ctrl = nullptr;

            switch (def.type)
            {
            case ToolParamType::Bool:
            {
                b.check = new wxCheckBox(this, wxID_ANY, A11y::toWx(def.label));
                b.check->SetValue(def.defaultBool);
                A11y::setAccessibleName(b.check, A11y::toWx(def.label));
                grid->AddSpacer(1);
                grid->Add(b.check, 1, wxEXPAND);
                ctrl = b.check;
                break;
            }
            case ToolParamType::Int:
            {
                const int minV = static_cast<int>(std::llround(def.minVal));
                const int maxV = static_cast<int>(std::llround(def.maxVal));
                const int defV = std::clamp(static_cast<int>(std::llround(def.defaultVal)), minV, maxV);
                b.spinInt = A11y::addSpinField(this, grid, labelText, minV, maxV, defV);
                ctrl = b.spinInt;
                break;
            }
            case ToolParamType::Double:
            {
                b.spinDouble = A11y::addSpinDoubleField(this, grid, labelText,
                                                        def.minVal, def.maxVal, def.defaultVal,
                                                        def.stepVal, std::max(0, def.decimals));
                ctrl = b.spinDouble;
                break;
            }
            case ToolParamType::Choice:
            {
                wxArrayString items;
                for (const std::string &c : def.choices)
                    items.Add(A11y::toWx(c));
                b.choice = A11y::addChoiceField(this, grid, labelText, items);
                const int sel = std::clamp(static_cast<int>(std::llround(def.defaultVal)),
                                           0, std::max(0, static_cast<int>(items.size()) - 1));
                if (!items.IsEmpty())
                    b.choice->SetSelection(sel);
                ctrl = b.choice;
                break;
            }
            }
            if (ctrl != nullptr)
            {
                if (!tip.IsEmpty())
                    ctrl->SetToolTip(tip);
                if (firstParamCtrl == nullptr)
                    firstParamCtrl = ctrl;
            }
            _bindings.push_back(b);
        }

        mainSizer->Add(grid, 1, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, 10);
    }

    auto * btnSizer = CreateStdDialogButtonSizer(wxOK | wxCANCEL);
    if (wxWindow * okBtn = FindWindow(wxID_OK))
        okBtn->SetLabel("&Run Tool");
    mainSizer->Add(btnSizer, 0, wxALL | wxEXPAND, 10);

    SetSizerAndFit(mainSizer);
    CentreOnParent();
    if (firstParamCtrl != nullptr)
        firstParamCtrl->SetFocus();
    else
        summaryCtrl->SetFocus();
}

ToolParamValues ToolDialog::getValues() const
{
    ToolParamValues values;
    for (const ParamBinding &b : _bindings)
    {
        switch (b.def.type)
        {
        case ToolParamType::Bool:
            values.setBool(b.def.key, b.check != nullptr ? b.check->GetValue() : b.def.defaultBool);
            break;
        case ToolParamType::Int:
            values.setInt(b.def.key, b.spinInt != nullptr ? b.spinInt->GetValue()
                                                          : static_cast<int>(b.def.defaultVal));
            break;
        case ToolParamType::Double:
            values.setDouble(b.def.key, b.spinDouble != nullptr ? b.spinDouble->GetValue()
                                                                : b.def.defaultVal);
            break;
        case ToolParamType::Choice:
            values.setChoice(b.def.key, b.choice != nullptr ? b.choice->GetSelection() : 0);
            break;
        }
    }
    return values;
}
