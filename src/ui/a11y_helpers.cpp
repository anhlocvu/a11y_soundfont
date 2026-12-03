/***************************************************************************
**  a11y_soundfont - Accessible wxWidgets UI helpers for NVDA / UIA       **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#include "a11y_helpers.h"
#include <wx/settings.h>
#include <algorithm>

#ifdef __WXMSW__
#include <windows.h>
#include <oleacc.h>
#include <oaidl.h>
#ifndef EVENT_OBJECT_LIVEREGIONCHANGED
#define EVENT_OBJECT_LIVEREGIONCHANGED 0x8019
#endif
static const GUID kLiveSettingPropGuid = {
    0xc12bcd8e, 0x2a8e, 0x4950, {0x8a, 0xe7, 0x36, 0x25, 0x11, 0x1d, 0x58, 0xeb}
};
static const GUID kAccNamePropGuid = {
    0x608d3df8, 0x8128, 0x4aa7, {0xa4, 0x28, 0xf5, 0x5e, 0x49, 0x26, 0x72, 0x91}
};
static const CLSID kClsidAccPropServices = {
    0xb5f8350b, 0x0548, 0x48b1, {0xa6, 0xee, 0x88, 0xbd, 0x00, 0xb4, 0xa5, 0xe7}
};
static const IID kIidIAccPropServices = {
    0x6e26e776, 0x04f0, 0x495d, {0x80, 0xe4, 0x33, 0x30, 0x35, 0x2e, 0x31, 0x69}
};
#endif

namespace A11y
{
wxString stripMnemonic(const wxString &label);

#if wxUSE_ACCESSIBILITY
class NamedWindowAccessible : public wxWindowAccessible
{
public:
    NamedWindowAccessible(wxWindow * win, wxString name, wxAccRole roleOverride) :
        wxWindowAccessible(win),
        _name(std::move(name)),
        _roleOverride(roleOverride)
    {}

    wxAccStatus GetName(int childId, wxString * name) override
    {
        if (childId == wxACC_SELF && name != nullptr && !_name.IsEmpty())
        {
            *name = _name;
            return wxACC_OK;
        }
        return wxWindowAccessible::GetName(childId, name);
    }

    wxAccStatus GetRole(int childId, wxAccRole * role) override
    {
        if (childId == wxACC_SELF && _roleOverride != wxROLE_NONE && role != nullptr)
        {
            *role = _roleOverride;
            return wxACC_OK;
        }
        return wxWindowAccessible::GetRole(childId, role);
    }

private:
    wxString _name;
    wxAccRole _roleOverride;
};

class LiveStatusAccessible : public wxWindowAccessible
{
public:
    explicit LiveStatusAccessible(wxWindow * win) : wxWindowAccessible(win) {}

    wxAccStatus GetRole(int childId, wxAccRole * role) override
    {
        if (childId == wxACC_SELF && role != nullptr)
        {
            *role = wxROLE_SYSTEM_STATUSBAR;
            return wxACC_OK;
        }
        return wxWindowAccessible::GetRole(childId, role);
    }

    wxAccStatus GetName(int childId, wxString * name) override
    {
        if (childId == wxACC_SELF && name != nullptr && GetWindow() != nullptr)
        {
            *name = stripMnemonic(GetWindow()->GetLabel());
            return wxACC_OK;
        }
        return wxWindowAccessible::GetName(childId, name);
    }
};
#endif

wxString stripMnemonic(const wxString &label)
{
    wxString out;
    out.reserve(label.size());
    for (size_t i = 0; i < label.size(); ++i)
    {
        if (label[i] == '&')
        {
            if (i + 1 < label.size() && label[i + 1] == '&')
            {
                out.Append('&');
                ++i;
            }
            continue;
        }
        out.Append(label[i]);
    }
    return out;
}

static wxString cleanLabelForUia(const wxString &labelText)
{
    wxString clean = stripMnemonic(labelText);
    if (!clean.IsEmpty() && clean.EndsWith(":"))
        clean.RemoveLast();
    return clean;
}

static bool setHwndAccName(wxWindow * window, const wxString &name)
{
#ifdef __WXMSW__
    if (window == nullptr || name.IsEmpty())
        return false;
    HWND hwnd = static_cast<HWND>(window->GetHandle());
    if (hwnd == nullptr)
        return false;
    IAccPropServices * accProp = nullptr;
    if (SUCCEEDED(::CoCreateInstance(kClsidAccPropServices, nullptr, CLSCTX_INPROC_SERVER,
                                     kIidIAccPropServices, reinterpret_cast<void **>(&accProp))) &&
        accProp != nullptr)
    {
        const HRESULT hr = accProp->SetHwndPropStr(hwnd, OBJID_CLIENT, CHILDID_SELF,
                                                   kAccNamePropGuid, name.wc_str());
        accProp->Release();
        return SUCCEEDED(hr);
    }
#else
    (void)window;
    (void)name;
#endif
    return false;
}

void setAccessibleName(wxWindow * window, const wxString &name, wxAccRole roleOverride)
{
    if (window == nullptr)
        return;
    window->SetName(name);
#if wxUSE_ACCESSIBILITY
    if (dynamic_cast<wxTextCtrl *>(window) != nullptr && roleOverride == wxROLE_NONE && setHwndAccName(window, name))
        return;
    window->SetAccessible(new NamedWindowAccessible(window, name, roleOverride));
    // Propagate name to composite child edit boxes (e.g. wxSpinCtrlDouble / wxSpinCtrl inner wxTextCtrl)
    for (wxWindow * child : window->GetChildren())
    {
        if (dynamic_cast<wxTextCtrl *>(child) != nullptr)
        {
            child->SetName(name);
            if (!setHwndAccName(child, name))
                child->SetAccessible(new NamedWindowAccessible(child, name, wxROLE_NONE));
        }
    }
#else
    (void)roleOverride;
#endif
}

wxStaticText * addLabeledControl(wxWindow * parent,
                                 wxFlexGridSizer * grid,
                                 const wxString &labelText,
                                 wxWindow * ctrl,
                                 int ctrlFlags)
{
    wxStaticText * lbl = new wxStaticText(parent, wxID_ANY, labelText);
    if (ctrl != nullptr)
        setAccessibleName(ctrl, cleanLabelForUia(labelText));
    grid->Add(lbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    grid->Add(ctrl, 1, ctrlFlags);
    return lbl;
}

wxTextCtrl * addTextField(wxWindow * parent,
                          wxFlexGridSizer * grid,
                          const wxString &labelText,
                          const wxString &initialValue,
                          long style,
                          const wxSize &size)
{
    wxStaticText * lbl = new wxStaticText(parent, wxID_ANY, labelText);
    auto * ctrl = new wxTextCtrl(parent, wxID_ANY, initialValue, wxDefaultPosition, size, style);
    setAccessibleName(ctrl, cleanLabelForUia(labelText));
    grid->Add(lbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    grid->Add(ctrl, 1, wxEXPAND | wxALIGN_CENTER_VERTICAL);
    return ctrl;
}

wxSpinCtrl * addSpinField(wxWindow * parent,
                          wxFlexGridSizer * grid,
                          const wxString &labelText,
                          int minVal,
                          int maxVal,
                          int initialVal)
{
    wxStaticText * lbl = new wxStaticText(parent, wxID_ANY, labelText);
    auto * ctrl = new wxSpinCtrl(parent, wxID_ANY, wxString::Format("%d", initialVal),
                                 wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS,
                                 minVal, maxVal, initialVal);
    setAccessibleName(ctrl, cleanLabelForUia(labelText));
    grid->Add(lbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    grid->Add(ctrl, 1, wxEXPAND | wxALIGN_CENTER_VERTICAL);
    return ctrl;
}

wxSpinCtrlDouble * addSpinDoubleField(wxWindow * parent,
                                      wxFlexGridSizer * grid,
                                      const wxString &labelText,
                                      double minVal,
                                      double maxVal,
                                      double initialVal,
                                      double stepVal,
                                      int decimals)
{
    wxStaticText * lbl = new wxStaticText(parent, wxID_ANY, labelText);
    auto * ctrl = new wxSpinCtrlDouble(parent, wxID_ANY, wxEmptyString,
                                       wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS,
                                       minVal, maxVal, initialVal, stepVal);
    ctrl->SetDigits(static_cast<unsigned int>(std::max(0, decimals)));
    setAccessibleName(ctrl, cleanLabelForUia(labelText));
    grid->Add(lbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    grid->Add(ctrl, 1, wxEXPAND | wxALIGN_CENTER_VERTICAL);
    return ctrl;
}

wxChoice * addChoiceField(wxWindow * parent,
                          wxFlexGridSizer * grid,
                          const wxString &labelText,
                          const wxArrayString &choices)
{
    wxStaticText * lbl = new wxStaticText(parent, wxID_ANY, labelText);
    auto * ctrl = new wxChoice(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, choices);
    setAccessibleName(ctrl, cleanLabelForUia(labelText));
    grid->Add(lbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    grid->Add(ctrl, 1, wxEXPAND | wxALIGN_CENTER_VERTICAL);
    return ctrl;
}

static void applySystemThemeRecursive(wxWindow * window)
{
    if (window == nullptr)
        return;
    if (dynamic_cast<wxTextCtrl *>(window) != nullptr ||
        dynamic_cast<wxListCtrl *>(window) != nullptr ||
        dynamic_cast<wxTreeCtrl *>(window) != nullptr)
    {
        window->SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW));
        window->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT));
    }
    else
    {
        window->SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE));
        window->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNTEXT));
    }
    for (wxWindow * child : window->GetChildren())
        applySystemThemeRecursive(child);
    window->Refresh();
}

void applySystemTheme(wxWindow * window)
{
    if (window == nullptr)
        return;
    window->SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE));
    window->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNTEXT));
}

void installSysColourHandler(wxWindow * topWindow)
{
    if (topWindow == nullptr)
        return;
    topWindow->Bind(wxEVT_SYS_COLOUR_CHANGED, [topWindow](wxSysColourChangedEvent &ev) {
        applySystemThemeRecursive(topWindow);
        ev.Skip();
    });
}

wxStaticText * createLiveRegion(wxWindow * parent)
{
    auto * live = new wxStaticText(parent, wxID_ANY, wxString(), wxDefaultPosition, wxSize(1, 1), wxST_NO_AUTORESIZE);
    live->SetMaxSize(wxSize(1, 1));
#if wxUSE_ACCESSIBILITY
    live->SetAccessible(new LiveStatusAccessible(live));
#endif
#ifdef __WXMSW__
    if (HWND hwnd = static_cast<HWND>(live->GetHandle()))
    {
        IAccPropServices * accProp = nullptr;
        if (SUCCEEDED(::CoCreateInstance(kClsidAccPropServices, nullptr, CLSCTX_INPROC_SERVER,
                                         kIidIAccPropServices, reinterpret_cast<void **>(&accProp))) && accProp != nullptr)
        {
            VARIANT var{};
            var.vt = VT_I4;
            var.lVal = 1; // Polite UIA LiveSetting
            accProp->SetHwndProp(hwnd, OBJID_CLIENT, CHILDID_SELF, kLiveSettingPropGuid, var);
            accProp->Release();
        }
    }
#endif
    return live;
}

void announce(wxWindow * liveLabel, wxStatusBar * statusBar, const wxString &message)
{
    if (statusBar != nullptr)
        statusBar->SetStatusText(message, 0);

    if (liveLabel != nullptr)
    {
        liveLabel->SetLabel(message);
#ifdef __WXMSW__
        if (HWND hwnd = static_cast<HWND>(liveLabel->GetHandle()))
        {
            ::NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, hwnd, OBJID_CLIENT, CHILDID_SELF);
            ::NotifyWinEvent(EVENT_OBJECT_LIVEREGIONCHANGED, hwnd, OBJID_CLIENT, CHILDID_SELF);
        }
#endif
    }
}

void restoreListFocus(wxListCtrl * list, long row)
{
    if (list == nullptr)
        return;
    const long count = list->GetItemCount();
    if (count > 0)
    {
        const long clamped = std::clamp<long>(row, 0, count - 1);
        list->SetItemState(clamped, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED,
                           wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED);
        list->EnsureVisible(clamped);
    }
    list->SetFocus();
}

wxTreeItemId findNeighborBeforeDelete(wxTreeCtrl * tree, const wxTreeItemId &item)
{
    if (tree == nullptr || !item.IsOk())
        return wxTreeItemId();

    wxTreeItemId next = tree->GetNextSibling(item);
    if (next.IsOk())
        return next;

    wxTreeItemId prev = tree->GetPrevSibling(item);
    if (prev.IsOk())
        return prev;

    return tree->GetItemParent(item);
}

void restoreTreeFocus(wxTreeCtrl * tree, const wxTreeItemId &item)
{
    if (tree == nullptr)
        return;
    if (item.IsOk())
    {
        tree->SelectItem(item);
        tree->EnsureVisible(item);
    }
    tree->SetFocus();
}

std::string truncateUtf8(const std::string &utf8, size_t maxBytes)
{
    if (utf8.size() <= maxBytes)
        return utf8;
    size_t len = maxBytes;
    while (len > 0 && (static_cast<unsigned char>(utf8[len]) & 0xC0u) == 0x80u)
        --len;
    return utf8.substr(0, len);
}

void showAccessibleTextReport(wxWindow * parent, const wxString &title, const wxString &body)
{
    wxDialog dlg(parent, wxID_ANY, title, wxDefaultPosition, wxSize(600, 420),
                 wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
    applySystemTheme(&dlg);
    installSysColourHandler(&dlg);

    auto * sizer = new wxBoxSizer(wxVERTICAL);
    auto * txt = new wxTextCtrl(&dlg, wxID_ANY, body, wxDefaultPosition, wxDefaultSize,
                                wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2);
    setAccessibleName(txt, title + " Output");
    sizer->Add(txt, 1, wxALL | wxEXPAND, 10);

    auto * btnSizer = dlg.CreateStdDialogButtonSizer(wxOK);
    if (wxWindow * okBtn = dlg.FindWindow(wxID_OK))
        okBtn->SetLabel("&Close");
    sizer->Add(btnSizer, 0, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, 10);

    dlg.SetSizer(sizer);
    dlg.CentreOnParent();
    txt->SetFocus();
    dlg.ShowModal();
}

} // namespace A11y
