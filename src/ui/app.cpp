/***************************************************************************
**  a11y_soundfont - Accessible wxWidgets Application Entry Point         **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#include "main_frame.h"
#include <wx/wx.h>

class A11ySoundfontApp : public wxApp
{
public:
    bool OnInit() override
    {
        if (!wxApp::OnInit())
            return false;

        SetAppName("a11y_soundfont");
        SetVendorName("a11y_soundfont");

        _frame = new MainFrame();
        _frame->Show(true);
        _frame->Raise();
        _frame->CallAfter([frame = _frame]() { frame->focusInitialPane(); });

        if (argc > 1)
        {
            const wxScopedCharBuffer buf = argv[1].utf8_str();
            if (buf)
                _frame->openSoundfontFile(std::string(buf.data(), buf.length()));
        }
        return true;
    }

    int FilterEvent(wxEvent &event) override
    {
        if (event.GetEventType() == wxEVT_KEY_UP && _frame != nullptr)
        {
            if (auto * kev = dynamic_cast<wxKeyEvent *>(&event))
            {
                if (_frame->handleGlobalKeyUp(*kev))
                    return Event_Processed;
            }
        }
        return wxApp::FilterEvent(event);
    }

    int OnExit() override
    {
        _frame = nullptr;
        return wxApp::OnExit();
    }

private:
    MainFrame * _frame = nullptr;
};

wxIMPLEMENT_APP(A11ySoundfontApp);
