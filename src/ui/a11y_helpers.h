/***************************************************************************
**  a11y_soundfont - Accessible wxWidgets UI helpers for NVDA / UIA       **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#ifndef A11Y_HELPERS_H
#define A11Y_HELPERS_H

#include <wx/access.h>
#include <wx/listctrl.h>
#include <wx/spinctrl.h>
#include <wx/treectrl.h>
#include <wx/wx.h>
#include <string>

namespace A11y
{

inline wxString toWx(const std::string &utf8)
{
    return wxString::FromUTF8(utf8.c_str());
}

inline std::string toUtf8(const wxString &s)
{
    const wxScopedCharBuffer buf = s.utf8_str();
    return buf ? std::string(buf.data(), buf.length()) : std::string();
}

/// Strip Win32 '&' mnemonic markers for clean UIA/NVDA names.
wxString stripMnemonic(const wxString &label);

/// Installs a lightweight wxWindowAccessible override returning a non-empty UIA/MSAA Name
/// for self while preserving child element accessibility (tree items, tabs, spin buttons).
void setAccessibleName(wxWindow * window, const wxString &name, wxAccRole roleOverride = wxROLE_NONE);

/// Creates the wxStaticText label BEFORE attaching ctrl + sets accessible UIA Name.
/// Prefer addTextField / addSpinField / addSpinDoubleField / addChoiceField below.
wxStaticText * addLabeledControl(wxWindow * parent,
                                 wxFlexGridSizer * grid,
                                 const wxString &labelText,
                                 wxWindow * ctrl,
                                 int ctrlFlags = wxEXPAND | wxALIGN_CENTER_VERTICAL);

wxTextCtrl * addTextField(wxWindow * parent,
                          wxFlexGridSizer * grid,
                          const wxString &labelText,
                          const wxString &initialValue = wxEmptyString,
                          long style = 0,
                          const wxSize &size = wxDefaultSize);

wxSpinCtrl * addSpinField(wxWindow * parent,
                          wxFlexGridSizer * grid,
                          const wxString &labelText,
                          int minVal,
                          int maxVal,
                          int initialVal);

wxSpinCtrlDouble * addSpinDoubleField(wxWindow * parent,
                                      wxFlexGridSizer * grid,
                                      const wxString &labelText,
                                      double minVal,
                                      double maxVal,
                                      double initialVal,
                                      double stepVal,
                                      int decimals);

wxChoice * addChoiceField(wxWindow * parent,
                          wxFlexGridSizer * grid,
                          const wxString &labelText,
                          const wxArrayString &choices);

/// Applies OS High Contrast / system window theme colors recursively across window & descendants.
void applySystemTheme(wxWindow * window);
void installSysColourHandler(wxWindow * topWindow);

/// Creates a compact screen-reader live region (UIA LiveSetting=Polite on Windows).
wxStaticText * createLiveRegion(wxWindow * parent);

/// Announces a concise message to screen readers via live region + status bar without stealing focus.
void announce(wxWindow * liveLabel, wxStatusBar * statusBar, const wxString &message);

/// Restores selection and focus deterministically on a wxListCtrl row after editing or deletion.
void restoreListFocus(wxListCtrl * list, long row);

/// Restores focus deterministically to a neighbor item in a wxTreeCtrl after deletion.
wxTreeItemId findNeighborBeforeDelete(wxTreeCtrl * tree, const wxTreeItemId &item);
void restoreTreeFocus(wxTreeCtrl * tree, const wxTreeItemId &item);

/// Safely truncates UTF-8 text to <= maxBytes without splitting multi-byte codepoints.
std::string truncateUtf8(const std::string &utf8, size_t maxBytes);

/// Displays a multi-line text report in a keyboard- and NVDA-navigable read-only dialog.
void showAccessibleTextReport(wxWindow * parent, const wxString &title, const wxString &body);

/// Builds a hidden/subtle screen-reader live-status control using wxAccessible.
wxStaticText * createLiveRegion(wxWindow * parent);

} // namespace A11y

#endif // A11Y_HELPERS_H
