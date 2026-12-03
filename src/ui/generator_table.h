/***************************************************************************
**  a11y_soundfont - Accessible Generator & Modulator Table Panel         **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#ifndef GENERATOR_TABLE_H
#define GENERATOR_TABLE_H

#include "basetypes.h"
#include "eltid.h"
#include <wx/listctrl.h>
#include <wx/notebook.h>
#include <wx/wx.h>
#include <functional>
#include <vector>

class SoundfontManager;

/// Accessible wxListCtrl (Report mode) for SF2 Generators (Enter/F2 dialog) + Modulators tab.
class GeneratorTablePanel : public wxPanel
{
public:
    GeneratorTablePanel(wxWindow * parent,
                        SoundfontManager * sm,
                        std::function<void(const wxString &)> onAnnounce,
                        std::function<void(const EltID &)> onElementEdited = nullptr);

    void loadElement(const EltID &id, const EltID &partnerId = EltID(elementUnknown));
    void focusPrimaryControl();

private:
    void populateGenerators();
    void populateModulators();
    void finishGeneratorChange(bool pairedMode, const EltID &targetId);
    void editGeneratorAtRow(long row);
    void resetGeneratorAtRow(long row);
    void addModulator();
    bool editModulatorAtRow(long row, bool commitImmediately = true);
    void deleteModulatorAtRow(long row);

    std::string formatGeneratorValue(AttributeType champ, bool isSet, AttributeValue val, bool isPrst) const;
    bool parseGeneratorInput(AttributeType champ, bool isPrst, const std::string &text, AttributeValue &outVal) const;
    static std::string describeModulatorSource(SFModulator mod);
    std::string describeModulatorRow(const ModulatorData &mod, bool isPrst) const;

    SoundfontManager * _sm;
    std::function<void(const wxString &)> _onAnnounce;
    std::function<void(const EltID &)> _onElementEdited;
    EltID _elementId;
    EltID _globalId;
    EltID _zoneId;
    EltID _partnerZoneId;
    bool _isPrst = false;
    bool _hasZone = false;
    bool _hasPartnerZone = false;

    wxStaticText * _lblHeader = nullptr;
    wxNotebook * _tabs = nullptr;
    wxListCtrl * _genList = nullptr;
    wxListCtrl * _modList = nullptr;

    std::vector<AttributeType> _genFields;

    struct ModRowEntry
    {
        EltID ownerZoneId{elementUnknown};
        int modIndex = -1;
        int partnerModIndex = -1;
        bool isRightOnly = false;
    };
    std::vector<ModRowEntry> _modRows;
};

#endif // GENERATOR_TABLE_H
