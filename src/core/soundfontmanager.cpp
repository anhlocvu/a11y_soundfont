/***************************************************************************
**                                                                        **
**  Polyphone, a soundfont editor                                         **
**  Copyright (C) 2013-2024 Davy Triponney                                **
**                                                                        **
**  This program is free software: you can redistribute it and/or modify  **
**  it under the terms of the GNU General Public License as published by  **
**  the Free Software Foundation, either version 3 of the License, or     **
**  (at your option) any later version.                                   **
**                                                                        **
**  This program is distributed in the hope that it will be useful,       **
**  but WITHOUT ANY WARRANTY; without even the implied warranty of        **
**  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the          **
**  GNU General Public License for more details.                          **
**                                                                        **
**  You should have received a copy of the GNU General Public License     **
**  along with this program. If not, see http://www.gnu.org/licenses/.    **
**                                                                        **
****************************************************************************
**           Author: Davy Triponney                                       **
**  Website/Contact: https://www.polyphone.io                             **
**             Date: 01.01.2013                                           **
***************************************************************************/

#include "soundfontmanager.h"
#include <algorithm>
#include <cstring>
#include <sstream>
#include "soundfonts.h"
#include "soundfont.h"
#include "smpl.h"
#include "instprst.h"
#include "division.h"
#include "modulator.h"
#include "actionmanager.h"
#include "action.h"
#include "solomanager.h"
#include "utils.h"
#include "treemodel.h"
#include "soundfontbuilder.h"
#include "coresettings.h"

namespace
{
template <typename T>
bool vecContains(const std::vector<T> &vec, const T &val)
{
    return std::find(vec.begin(), vec.end(), val) != vec.end();
}

template <typename T>
int vecIndexOf(const std::vector<T> &vec, const T &val)
{
    auto it = std::find(vec.begin(), vec.end(), val);
    return it == vec.end() ? -1 : static_cast<int>(std::distance(vec.begin(), it));
}
} // namespace

namespace
{
std::mutex g_smSingletonMutex;
}

SoundfontManager * SoundfontManager::s_instance = nullptr;

SoundfontManager * SoundfontManager::getInstance()
{
    std::lock_guard<std::mutex> lock(g_smSingletonMutex);
    if (s_instance == nullptr)
        s_instance = new SoundfontManager();
    return s_instance;
}

void SoundfontManager::kill()
{
    std::lock_guard<std::mutex> lock(g_smSingletonMutex);
    if (s_instance != nullptr)
    {
        delete s_instance;
        s_instance = nullptr;
    }
}


void SoundfontManager::addListener(ISoundfontListener * listener)
{
    std::lock_guard<std::mutex> lock(_listenerMutex);
    if (listener != nullptr && !vecContains(_listeners, listener))
        _listeners.push_back(listener);
}

void SoundfontManager::removeListener(ISoundfontListener * listener)
{
    std::lock_guard<std::mutex> lock(_listenerMutex);
    auto it = std::find(_listeners.begin(), _listeners.end(), listener);
    if (it != _listeners.end())
        _listeners.erase(it);
}

void SoundfontManager::emitNewSoundfontLoaded(int sf2Index)
{
    std::vector<ISoundfontListener *> snapshot;
    {
        std::lock_guard<std::mutex> lock(_listenerMutex);
        snapshot = _listeners;
    }
    for (ISoundfontListener * l : snapshot)
        l->onSoundfontLoaded(sf2Index);
}

void SoundfontManager::notifyEditingDone(const std::string &editingSource, const std::vector<int> &sf2Indexes)
{
    std::vector<ISoundfontListener *> snapshot;
    {
        std::lock_guard<std::mutex> lock(_listenerMutex);
        snapshot = _listeners;
    }
    for (ISoundfontListener * l : snapshot)
        l->onEditingDone(editingSource, sf2Indexes);
}

void SoundfontManager::notifySoundfontClosed(int indexSf2)
{
    std::vector<ISoundfontListener *> snapshot;
    {
        std::lock_guard<std::mutex> lock(_listenerMutex);
        snapshot = _listeners;
    }
    for (ISoundfontListener * l : snapshot)
        l->onSoundfontClosed(indexSf2);
}

void SoundfontManager::notifyInputModulatorChanged(int controllerNumber, bool isBipolar, bool isDescending)
{
    std::vector<ISoundfontListener *> snapshot;
    {
        std::lock_guard<std::mutex> lock(_listenerMutex);
        snapshot = _listeners;
    }
    for (ISoundfontListener * l : snapshot)
        l->onInputModulatorChanged(controllerNumber, isBipolar, isDescending);
}

void SoundfontManager::notifyParameterForCustomizingKeyboardChanged()
{
    std::vector<ISoundfontListener *> snapshot;
    {
        std::lock_guard<std::mutex> lock(_listenerMutex);
        snapshot = _listeners;
    }
    for (ISoundfontListener * l : snapshot)
        l->onParameterForCustomizingKeyboardChanged();
}

void SoundfontManager::notifyErrorEncountered(const std::string &text)
{
    std::vector<ISoundfontListener *> snapshot;
    {
        std::lock_guard<std::mutex> lock(_listenerMutex);
        snapshot = _listeners;
    }
    for (ISoundfontListener * l : snapshot)
        l->onErrorEncountered(text);
}

TreeModel * SoundfontManager::getModel(int indexSf2)
{
    return _soundfonts->getModel(indexSf2);
}

SoundfontManager::SoundfontManager() :
    _soundfonts(new Soundfonts()),
    _undoRedo(new ActionManager()),
    _solo(new SoloManager(this)),
    _parameterForCustomizingKeyboardChanged(false)
{
    _undoRedo->setDropIdCallback([this](EltID id) { onDropId(id); });
}

SoundfontManager::~SoundfontManager()
{
    delete _solo;
    delete _undoRedo;
    delete _soundfonts;
}

// Ajout / suppression des données
void SoundfontManager::remove(EltID id, int *message)
{
    int closedSf2 = -1;
    {
        std::lock_guard<std::recursive_mutex> locker(_mutex);
        if (this->remove(id, false, true, message) == 0 && id.typeElement == elementSf2)
            closedSf2 = id.indexSf2;
    }
    if (closedSf2 >= 0)
        notifySoundfontClosed(closedSf2);
}

void SoundfontManager::onDropId(EltID id)
{
    int closedSf2 = -1;
    {
        std::lock_guard<std::recursive_mutex> locker(_mutex);
        if (this->remove(id, true, false) == 0 && id.typeElement == elementSf2)
            closedSf2 = id.indexSf2;
    }
    if (closedSf2 >= 0)
        notifySoundfontClosed(closedSf2);
}

// Accès / modification des propriétés
bool SoundfontManager::isSet(EltID id, AttributeType champ)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    bool value = false;
    if (!this->isValid(id))
        return value;

    // Type d'élément à analyser
    switch (id.typeElement)
    {
    case elementSf2:
        // Analyse d'un sf2
        value = true;
        break;
    case elementSmpl:
        // Analyse d'un sample
        value = true;
        break;
    case elementInst:
        // Analyse d'un instrument
        value = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getGlobalDivision()->isSet(champ);
        break;
    case elementPrst:
        // Analyse d'un preset
        switch (champ)
        {
        case champ_wPreset:
        case champ_wBank:
        case champ_dwLibrary:
        case champ_dwGenre:
        case champ_dwMorphology:
            value = true;
            break;
        default:
            value = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getGlobalDivision()->isSet(champ);
        }
        break;
    case elementInstSmpl:{
        // Analyse d'un sample lié à un instrument
        Division *tmp = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivision(id.indexElt2);
        value = tmp->isSet(champ);
    }break;
    case elementPrstInst:{
        // Analyse d'un instrument lié à un preset
        Division *tmp = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivision(id.indexElt2);
        value = tmp->isSet(champ);
    }break;
    case elementInstMod:
        // Analyse d'un mod d'un instrument
        value = true;
        break;
    case elementPrstMod:
        // Analyse d'un mod d'un preset
        value = true;
        break;
    case elementInstSmplMod:
        // Analyse d'un mod d'un sample lié à un instrument
        value = true;
        break;
    case elementPrstInstMod:
        // Analyse d'un mod d'un instrument lié à un preset
        value = true;
        break;
    case elementSf2Mod:
        value = true;
        break;
    default:
        break;
    }
    return value;
}

AttributeValue SoundfontManager::get(EltID id, AttributeType champ)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    AttributeValue value;
    value.dwValue = 0;
    if (!this->isValid(id))
        return value;

    // Type d'élément à analyser
    switch (id.typeElement)
    {
    case elementSf2:{
        // Analyse d'un SF2
        Soundfont *tmp = _soundfonts->getSoundfont(id.indexSf2);
        switch (champ)
        {
        case champ_IFIL:
            value.sfVerValue = tmp->_IFIL;
            break;
        case champ_IVER:
            value.sfVerValue = tmp->_IVER;
            break;
        case champ_wBpsInit:
            value.wValue = tmp->_wBpsInit;
            break;
        case champ_wBpsSave:
            value.wValue = tmp->_wBpsSave;
            break;
        case champ_customDefaultMods:
            value.wValue = tmp->hasCustomDefaultModulators() ? 1 : 0;
            break;
        default:
            break;
        }
    }break;
    case elementSmpl:{
        // Analyse d'un sample
        Smpl *tmp = _soundfonts->getSoundfont(id.indexSf2)->getSample(id.indexElt);
        switch (champ)
        {
        case champ_dwStart16:
            value.dwValue = tmp->_sound.getUInt32(champ_dwStart16); break;
        case champ_dwStart24:
            value.dwValue = tmp->_sound.getUInt32(champ_dwStart24); break;
        case champ_dwLength:
            value.dwValue = tmp->_sound.getUInt32(champ_dwLength); break;
        case champ_dwStartLoop:
            value.dwValue = tmp->_sound.getUInt32(champ_dwStartLoop); break;
        case champ_dwEndLoop:
            value.dwValue = tmp->_sound.getUInt32(champ_dwEndLoop); break;
        case champ_dwSampleRate:
            value.dwValue = tmp->_sound.getUInt32(champ_dwSampleRate); break;
        case champ_bpsFile:
            value.wValue = tmp->_sound.getUInt32(champ_bpsFile); break;
        case champ_wChannel:
            value.wValue = tmp->_sound.getUInt32(champ_wChannel); break;
        case champ_wChannels:
            value.wValue = tmp->_sound.getUInt32(champ_wChannels); break;
        case champ_byOriginalPitch:
            value.bValue = tmp->_sound.getUInt32(champ_byOriginalPitch); break;
        case champ_chPitchCorrection:
            value.cValue = tmp->_sound.getInt32(champ_chPitchCorrection); break;
        case champ_wSampleLink:
            value.wValue = tmp->_wSampleLink; break;
        case champ_sfSampleType:
            value.sfLinkValue = tmp->_sfSampleType; break;
        default:
            break;
        }
    }break;
    case elementInst:{
        // Analyse d'un instrument
        InstPrst *tmp = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt);
        switch (champ)
        {
        case champ_mute:
            value.dwValue = 0;
            break;
        case champ_alwaysPlayed:
            value.bValue = tmp->isAlwaysPlayed() ? 1 : 0;
            break;
        default:
            value = tmp->getGlobalDivision()->getGen(champ);
            break;
        }
    }break;
    case elementPrst:{
        // Analyse d'un preset
        InstPrst *tmp = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt);
        switch (champ)
        {
        case champ_wPreset: case champ_wBank:
            value.wValue = tmp->getExtraField(champ);
            break;
        case champ_dwLibrary: case champ_dwGenre: case champ_dwMorphology:
            value.dwValue = tmp->getExtraField(champ);
            break;
        case champ_mute:
            value.dwValue = 0;
            break;
        case champ_alwaysPlayed:
            value.bValue = tmp->isAlwaysPlayed() ? 1 : 0;
            break;
        default:
            value = tmp->getGlobalDivision()->getGen(champ);
            break;
        }
    }break;
    case elementInstSmpl:{
        // Analyse d'un sample lié à un instrument
        Division *tmp = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivision(id.indexElt2);
        switch (champ)
        {
        case champ_mute:
            value.bValue = (tmp->isMute() ? 1 : 0);
            break;
        case champ_alwaysPlayed:
            value.dwValue = 0;
            break;
        default:
            value = tmp->getGen(champ);
            break;
        }
    }break;
    case elementPrstInst:{
        // Analyse d'un instrument lié à un preset
        Division *tmp = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivision(id.indexElt2);
        switch (champ)
        {
        case champ_mute:
            value.bValue = (tmp->isMute() ? 1 : 0);
            break;
        case champ_alwaysPlayed:
            value.dwValue = 0;
            break;
        default:
            value = tmp->getGen(champ);
            break;
        }
    }break;
    case elementInstMod: case elementPrstMod: case elementInstSmplMod: case elementPrstInstMod: case elementSf2Mod:{
        // Analyse d'un mod
        Modulator *tmp = nullptr;
        switch (id.typeElement)
        {
        case elementSf2Mod:
            tmp = _soundfonts->getSoundfont(id.indexSf2)->getDefaultModulatorDivision()->getMod(id.indexMod);
            break;
        case elementInstMod:
            tmp = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getGlobalDivision()->getMod(id.indexMod);
            break;
        case elementPrstMod:
            tmp = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getGlobalDivision()->getMod(id.indexMod);
            break;
        case elementInstSmplMod:
            tmp = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivision(id.indexElt2)->getMod(id.indexMod);
            break;
        case elementPrstInstMod:
            tmp = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivision(id.indexElt2)->getMod(id.indexMod);
            break;
        default:
            break;
        }
        switch (champ)
        {
        case champ_sfModSrcOper:
            value.sfModValue = tmp->_data.srcOper; break;
        case champ_sfModDestOper:
            value.wValue = tmp->_data.destOper; break;
        case champ_modAmount:
            value.shValue = tmp->_data.amount; break;
        case champ_sfModAmtSrcOper:
            value.sfModValue = tmp->_data.amtSrcOper; break;
        case champ_sfModTransOper:
            value.sfTransValue = tmp->_data.transOper; break;
        case champ_indexMod:
            value.wValue = tmp->_data.index; break;
        default:
            break;
        }
    }break;
    case elementInstGen: case elementPrstGen: case elementInstSmplGen: case elementPrstInstGen:{
        // Analyse d'un gen
        Division * division = nullptr;
        switch (id.typeElement)
        {
        case elementInstGen:
            division = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getGlobalDivision();
            break;
        case elementPrstGen:
            division = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getGlobalDivision();
            break;
        case elementInstSmplGen:
            division = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivision(id.indexElt2);
            break;
        case elementPrstInstGen:
            division = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivision(id.indexElt2);
            break;
        default:
            break;
        }
        value = division->getGen(champ);
    }break;
    default:
        break;
    }

    return value;
}

Sound * SoundfontManager::getSound(EltID id)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    Sound * sound = nullptr;
    if (!this->isValid(id))
        return sound;

    if (id.typeElement == elementSmpl)
        sound = &_soundfonts->getSoundfont(id.indexSf2)->getSample(id.indexElt)->_sound;

    return sound;
}

std::string SoundfontManager::getQstr(EltID id, AttributeType champ)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    if (!this->isValid(id))
        return "";

    // Type d'élément à analyser
    std::string ret = "";
    switch (id.typeElement)
    {
    case elementSf2:{
        // Analyse d'un SF2
        Soundfont *tmp = _soundfonts->getSoundfont(id.indexSf2);
        switch (champ)
        {
        case champ_name:
            ret = tmp->_INAM; break;
        case champ_nameSort:
            ret = tmp->_nameSort; break;
        case champ_ISNG:
            ret = tmp->_ISNG; break;
        case champ_IROM:
            ret = tmp->_IROM; break;
        case champ_ICRD:
            ret = tmp->_ICRD; break;
        case champ_IENG:
            ret = tmp->_IENG; break;
        case champ_IPRD:
            ret = tmp->_IPRD; break;
        case champ_ICOP:
            ret = tmp->_ICOP; break;
        case champ_ICMT:
            ret = tmp->_ICMT; break;
        case champ_ISFT:
            ret = tmp->_ISFT; break;
        case champ_filenameInitial:
            ret = tmp->_fileNameInitial; break;
        case champ_filenameForData:
            ret = tmp->_fileNameForData; break;
        default:
            break;
        }
    }break;
    case elementSmpl:{
        // Analyse d'un sample
        Smpl *tmp = _soundfonts->getSoundfont(id.indexSf2)->getSample(id.indexElt);
        switch (champ)
        {
        case champ_name:
            ret = tmp->getName(); break;
        case champ_nameSort:
            ret = tmp->sortText(); break;
        case champ_filenameForData:
            ret = tmp->_sound.getFileName(); break;
        default:
            break;
        }
    }break;
    case elementInst:{
        // Analyse d'un instrument
        InstPrst *tmp = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt);
        switch (champ)
        {
        case champ_name:
            ret = tmp->getName(); break;
        case champ_nameSort:
            ret = tmp->sortText(); break;
        default:
            break;
        }
    }break;
    case elementPrst:{
        // Analyse d'un preset
        InstPrst *tmp = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt);
        switch (champ)
        {
        case champ_name:
            ret = tmp->getName(); break;
        case champ_nameSort:
            ret = tmp->sortText(); break;
        default:
            break;
        }
    }break;
    default:
        break;
    }

    return ret;
}

std::vector<float> SoundfontManager::getDataFloat(EltID idSmpl)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    std::vector<float> baRet;
    if (!this->isValid(idSmpl))
        return baRet;

    Smpl *tmp = _soundfonts->getSoundfont(idSmpl.indexSf2)->getSample(idSmpl.indexElt);
    return tmp->_sound.getDataFloat(false);
}

std::vector<int> SoundfontManager::getSiblings(EltID &id)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);

    if (!this->isValid(id, true, true))
        return std::vector<int>();

    std::vector<int> result;
    switch (id.typeElement)
    {
    case elementSf2:
        result = _soundfonts->getSoundfontIds();
        break;
    case elementSmpl: {
        for (Smpl* elt : _soundfonts->getSoundfont(id.indexSf2)->getSamples().values()) { if (!elt->isHidden()) result.push_back(elt->getId().indexElt); }
    } break;
    case elementInst: {
        for (InstPrst* elt : _soundfonts->getSoundfont(id.indexSf2)->getInstruments().values()) { if (!elt->isHidden()) result.push_back(elt->getId().indexElt); }
    } break;
    case elementPrst: {
        for (InstPrst* elt : _soundfonts->getSoundfont(id.indexSf2)->getPresets().values()) { if (!elt->isHidden()) result.push_back(elt->getId().indexElt); }
    } break;
    case elementInstSmpl: {
        for (Division* elt : _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivisions().values()) { if (!elt->isHidden()) result.push_back(elt->getId().indexElt2); }
    } break;
    case elementPrstInst: {
        for (Division* elt : _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivisions().values()) { if (!elt->isHidden()) result.push_back(elt->getId().indexElt2); }
    } break;
    case elementInstMod: {
        for (Modulator* elt : _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getGlobalDivision()->getMods().values()) { if (!elt->isHidden()) result.push_back(elt->_id); }
    } break;
    case elementPrstMod: {
        for (Modulator* elt : _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getGlobalDivision()->getMods().values()) { if (!elt->isHidden()) result.push_back(elt->_id); }
    } break;
    case elementInstSmplMod: {
        for (Modulator* elt : _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivision(id.indexElt2)->getMods().values()) { if (!elt->isHidden()) result.push_back(elt->_id); }
    } break;
    case elementPrstInstMod: {
        for (Modulator* elt : _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivision(id.indexElt2)->getMods().values()) { if (!elt->isHidden()) result.push_back(elt->_id); }
    } break;
    case elementSf2Mod: {
        for (Modulator* elt : _soundfonts->getSoundfont(id.indexSf2)->getDefaultModulatorDivision()->getMods().values()) { if (!elt->isHidden()) result.push_back(elt->_id); }
    } break;
    case elementInstGen: {
        Division * div = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getGlobalDivision();
        for (int i = 0; i < champ_endOper; i++)
            if (div->isSet((AttributeType)i))
                result.push_back(i);
    } break;
    case elementPrstGen: {
        Division * div = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getGlobalDivision();
        for (int i = 0; i < champ_endOper; i++)
            if (div->isSet((AttributeType)i))
                result.push_back(i);
    } break;
    case elementInstSmplGen: {
        Division * div = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivision(id.indexElt2);
        for (int i = 0; i < champ_endOper; i++)
            if (div->isSet((AttributeType)i))
                result.push_back(i);
    } break;
    case elementPrstInstGen: {
        Division * div = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivision(id.indexElt2);
        for (int i = 0; i < champ_endOper; i++)
            if (div->isSet((AttributeType)i))
                result.push_back(i);
    } break;
    default:
        break;
    }

    return result;
}

/// ACTION MANAGER ///

void SoundfontManager::endEditing(const std::string &editingSource)
{
    std::vector<int> sf2Indexes;
    bool notifyKeyboard = false;
    {
        std::lock_guard<std::recursive_mutex> locker(_mutex);
        sf2Indexes = _undoRedo->commitActionSet();
        notifyKeyboard = _parameterForCustomizingKeyboardChanged;
        _parameterForCustomizingKeyboardChanged = false;
    }

    if (!sf2Indexes.empty())
        notifyEditingDone(editingSource, sf2Indexes);
    if (notifyKeyboard)
        notifyParameterForCustomizingKeyboardChanged();
}

void SoundfontManager::clearNewEditing()
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    _undoRedo->clearCurrentActionSet();
    _parameterForCustomizingKeyboardChanged = false;
}

void SoundfontManager::revertNewEditing()
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    undo(_undoRedo->getCurrentActions());
    _undoRedo->clearCurrentActionSet();
    _parameterForCustomizingKeyboardChanged = false;
}

bool SoundfontManager::isUndoable(int indexSf2)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    return _undoRedo->isUndoable(indexSf2);
}

bool SoundfontManager::isRedoable(int indexSf2)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    return _undoRedo->isRedoable(indexSf2);
}

void SoundfontManager::undo(int indexSf2)
{
    std::vector<int> sf2Indexes;
    {
        std::lock_guard<std::recursive_mutex> locker(_mutex);
        sf2Indexes = undo(_undoRedo->undo(indexSf2));
    }
    if (!sf2Indexes.empty())
        notifyEditingDone("command:undo", sf2Indexes);
}

std::vector<int> SoundfontManager::undo(const std::vector<Action *> &actions)
{
    // Process actions in order
    std::vector<int> sf2Indexes;
    for (Action * action : actions)
    {
        if (!vecContains(sf2Indexes, action->id.indexSf2))
            sf2Indexes.push_back(action->id.indexSf2);
        switch (action->typeAction)
        {
        case Action::TypeCreation: {
            // Hide the element
            int message = 1;
            this->remove(action->id, false, false, &message);
        }break;
        case Action::TypeRemoval:
            // Display the element
            this->display(action->id);
            break;
        case Action::TypeUpdate:
        case Action::TypeChangeToDefault:
            // Back to the old value
            if (action->champ >= champ_filenameInitial && action->champ <= champ_nameSort)
                this->set(action->id, action->champ, action->qOldValue); // std::string
            else if (action->champ == champ_sampleData)
            {
                // Reinterpret data (std::vector<float>)
                int size = action->bOldValue.size() / sizeof(float);
                const float* ptr = reinterpret_cast<const float*>(action->bOldValue.data());
                std::vector<float> fOldValue(ptr, ptr + size);
                this->setData(action->id, fOldValue);
            }
            else if (action->champ == champ_sampleRawData)
                this->setRawData(action->id, action->bOldValue);
            else
                this->set(action->id, action->champ, action->vOldValue); // Valeur
            break;
        case Action::TypeChangeFromDefault:
            // Return to the old value, reset
            this->reset(action->id, action->champ);
            break;
        default:
            break;
        }
    }
    _undoRedo->clearCurrentActionSet();

    return sf2Indexes;
}

void SoundfontManager::redo(int indexSf2)
{
    std::vector<int> sf2Indexes;
    {
        std::lock_guard<std::recursive_mutex> locker(_mutex);
        std::vector<Action *> actions = _undoRedo->redo(indexSf2);

        // Process actions in reverse order
        Action * action;
        for (int i = actions.size() - 1; i >= 0; i--)
        {
            action = actions[i];
            if (!vecContains(sf2Indexes, action->id.indexSf2))
                sf2Indexes.push_back(action->id.indexSf2);
            switch (action->typeAction)
            {
            case Action::TypeCreation:
                // Display element
                this->display(action->id);
                break;
            case Action::TypeRemoval:{
                // Hide elemnet
                int message = 1;
                this->remove(action->id, false, false, &message);
            }break;
            case Action::TypeUpdate:
            case Action::TypeChangeFromDefault:
                // Apply again the new value
                if (action->champ >= champ_filenameInitial && action->champ <= champ_nameSort)
                    this->set(action->id, action->champ, action->qNewValue); // std::string
                else if (action->champ == champ_sampleData)
                {
                    // Reinterpret data (std::vector<float>)
                    int size = action->bNewValue.size() / sizeof(float);
                    const float* ptr = reinterpret_cast<const float*>(action->bNewValue.data());
                    std::vector<float> fNewValue(ptr, ptr + size);
                    this->setData(action->id, fNewValue);
                }
                else if (action->champ == champ_sampleRawData)
                    this->setRawData(action->id, action->bNewValue);
                else
                    this->set(action->id, action->champ, action->vNewValue); // Valeur
                break;
            case Action::TypeChangeToDefault:
                // Apply the new value, reset
                this->reset(action->id, action->champ);
                break;
            default:
                break;
            }
        }
        _undoRedo->clearCurrentActionSet();
    }

    if (!sf2Indexes.empty())
        notifyEditingDone("command:redo", sf2Indexes);
}

void SoundfontManager::markAsSaved(int indexSf2)
{
    {
        std::lock_guard<std::recursive_mutex> locker(_mutex);
        if (_soundfonts->getSoundfont(indexSf2) == nullptr)
            return;
        _soundfonts->getSoundfont(indexSf2)->_numEdition = this->_undoRedo->getEdition(indexSf2);
    }
    notifyEditingDone("command:save", {indexSf2});
}

bool SoundfontManager::isEdited(int indexSf2)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    if (_soundfonts->getSoundfont(indexSf2) == nullptr)
        return false;
    return this->_undoRedo->getEdition(indexSf2) != _soundfonts->getSoundfont(indexSf2)->_numEdition;
}

void SoundfontManager::setTemporary(int indexSf2, bool isTemporary)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    if (_soundfonts->getSoundfont(indexSf2) != nullptr)
        _soundfonts->getSoundfont(indexSf2)->_isTemporary = isTemporary;
}

bool SoundfontManager::isTemporary(int indexSf2)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    if (_soundfonts->getSoundfont(indexSf2) == nullptr)
        return false;
    return _soundfonts->getSoundfont(indexSf2)->_isTemporary;
}

// Add a child to ID
int SoundfontManager::add(EltID id)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    if (!this->isValid(id, false, true))
        return -1;

    int i = -1;

    switch (id.typeElement)
    {
    case elementSf2: {
        // Create a new SF2
        i = id.indexSf2 = _soundfonts->addSoundfont();

        // Initialisation bps
        AttributeValue valTmp;
        valTmp.wValue = 16;
        this->set(id, champ_wBpsInit, valTmp);
        this->set(id, champ_wBpsSave, valTmp);
    } break;
    case elementSmpl:
        // Create a new sample
        i = id.indexElt = _soundfonts->getSoundfont(id.indexSf2)->addSample();
        break;
    case elementInst:
        // Create a new instrument
        i = id.indexElt = _soundfonts->getSoundfont(id.indexSf2)->addInstrument();
        break;
    case elementPrst:
        // Create a new preset
        i = id.indexElt = _soundfonts->getSoundfont(id.indexSf2)->addPreset();
        break;
    case elementInstSmpl:
        // Add a new sample in an instrument
        i = id.indexElt2 = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->addDivision();
        break;
    case elementPrstInst:
        // Add a new instrument in a preset
        i = id.indexElt2 = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->addDivision();
        break;
    case elementInstMod: case elementPrstMod: case elementInstSmplMod: case elementPrstInstMod: case elementSf2Mod:{
        // Add a new mod
        Division *bag = nullptr;
        switch (id.typeElement)
        {
        case elementSf2Mod:
            // Default modulator of a soundfont
            bag = _soundfonts->getSoundfont(id.indexSf2)->getDefaultModulatorDivision();
            break;
        case elementInstMod:
            // For an instrument
            bag = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getGlobalDivision();
            break;
        case elementPrstMod:
            // For a preset
            bag = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getGlobalDivision();
            break;
        case elementInstSmplMod:
            // For a sample linked to an instrument
            bag = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivision(id.indexElt2);
            break;
        case elementPrstInstMod:
            // For an instrument linked to a preset
            bag = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivision(id.indexElt2);
            break;
        default:
            break;
        }
        i = id.indexMod = bag->addMod();

        // Fill the index
        AttributeValue val;
        val.wValue = id.indexMod;
        this->set(id, champ_indexMod, val);
    }break;
    default:
        break;
    }

    // Create and store an action
    Action *action = new Action();
    action->typeAction = Action::TypeCreation;
    action->id = id;
    this->_undoRedo->add(action);

    return i;
}

int SoundfontManager::remove(EltID id, bool permanently, bool storeAction, int *message)
{
    if (!this->isValid(id, permanently)) // Hidden ID are accepted for a permanent removal
        return 1;

    switch (id.typeElement)
    {
    case elementSf2:{
        permanently = true; // No undo possible after a file is closed
        storeAction = false;

        // Delete presets
        std::vector<InstPrst *> presets = _soundfonts->getSoundfont(id.indexSf2)->getPresets().values();
        for (int i = presets.size() - 1; i >= 0; i--)
            this->remove(presets[i]->getId(), true, storeAction, message);

        // Delete instruments
        std::vector<InstPrst *> instruments = _soundfonts->getSoundfont(id.indexSf2)->getInstruments().values();
        for (int i = instruments.size() - 1; i >= 0; i--)
            this->remove(instruments[i]->getId(), true, storeAction, message);

        // Delete samples
        std::vector<Smpl *> samples = _soundfonts->getSoundfont(id.indexSf2)->getSamples().values();
        for (int i = samples.size() - 1; i >= 0; i--)
            this->remove(samples[i]->getId(), true, storeAction, message);

        // Finally delete sf2 (caller notifies listeners after releasing _mutex)
        _soundfonts->deleteSoundfont(id.indexSf2);
        _undoRedo->dropSoundfont(id.indexSf2);
    }break;
    case elementSmpl:{
        // Check that no instruments use the sample
        std::vector<InstPrst *> instruments = _soundfonts->getSoundfont(id.indexSf2)->getInstruments().values();
        for (InstPrst * instTmp : instruments)
        {
            if (!instTmp->isHidden())
            {
                for (Division *bagTmp : instTmp->getDivisions().values())
                {
                    if (!bagTmp->isHidden() && bagTmp->isSet(champ_sampleID) &&
                            bagTmp->getGen(champ_sampleID).wValue == id.indexElt)
                    {
                        if (message != nullptr && (*message) % 2 != 0)
                            *message *= 2;
                        return 1;
                    }
                }
            }
        }

        // Linked sample?
        EltID id2(elementSmpl, id.indexSf2, 0, 0, 0);
        AttributeValue value;
        for (Smpl * smplTmp : _soundfonts->getSoundfont(id.indexSf2)->getSamples().values())
        {
            if (!smplTmp->isHidden() && smplTmp->_wSampleLink == id.indexElt)
            {
                id2 = smplTmp->getId();
                value.wValue = 0;
                this->set(id2, champ_wSampleLink, value);
                value.sfLinkValue = monoSample;
                this->set(id2, champ_sfSampleType, value);
            }
        }

        // Delete or hide the sample?
        if (permanently)
            _soundfonts->getSoundfont(id.indexSf2)->deleteSample(id.indexElt);
        else
            _soundfonts->getSoundfont(id.indexSf2)->getSample(id.indexElt)->setHidden(true);
    }break;
    case elementInst:{
        // Check that no presets use the instrument
        std::vector<InstPrst *> presets = _soundfonts->getSoundfont(id.indexSf2)->getPresets().values();
        for (InstPrst * prstTmp : presets)
        {
            if (!prstTmp->isHidden())
            {
                for (Division *bagTmp : prstTmp->getDivisions().values())
                {
                    if (!bagTmp->isHidden() && bagTmp->isSet(champ_instrument) &&
                            bagTmp->getGen(champ_instrument).wValue == id.indexElt)
                    {
                        if (message != nullptr && (*message) % 3 != 0)
                            *message *= 3;
                        return 1;
                    }
                }
            }
        }

        // Propagation aux samples liés
        std::vector<Division*> divisions = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivisions().values();
        for (int i = divisions.size() - 1; i >= 0; i--)
        {
            Division * division = divisions[i];
            if (permanently || !division->isHidden())
                this->remove(division->getId(), permanently, storeAction, message);
        }

        // Propagation aux mods associés
        EltID id2(elementInstMod, id.indexSf2, id.indexElt, 0, 0);
        std::vector<Modulator*> mods = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getGlobalDivision()->getMods().values();
        for (int i = mods.size() - 1; i >= 0; i--)
        {
            Modulator * mod = mods[i];
            id2.indexMod = mod->_id;
            if (permanently || !mod->isHidden())
                this->remove(id2, permanently, storeAction, message);
        }

        // Suppression des gens
        supprGenAndStore(id, storeAction);

        // Delete or hide the instrument?
        if (permanently)
            _soundfonts->getSoundfont(id.indexSf2)->deleteInstrument(id.indexElt);
        else
            _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->setHidden(true);
    }break;
    case elementPrst:{
        // Propagation aux instruments liés
        std::vector<Division*> divisions = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivisions().values();
        for (int i = divisions.size() - 1; i >= 0; i--)
        {
            Division * division = divisions[i];
            if (permanently || !division->isHidden())
                this->remove(division->getId(), permanently, storeAction, message);
        }

        // Propagation aux mods associés
        EltID id2(elementPrstMod, id.indexSf2, id.indexElt, 0, 0);
        std::vector<Modulator*> mods = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getGlobalDivision()->getMods().values();
        for (int i = mods.size() - 1; i >= 0; i--)
        {
            Modulator * mod = mods[i];
            id2.indexMod = mod->_id;
            if (permanently || !mod->isHidden())
                this->remove(id2, permanently, storeAction, message);
        }

        // Suppression des gens
        supprGenAndStore(id, storeAction);

        // Delete or hide the preset?
        if (permanently)
            _soundfonts->getSoundfont(id.indexSf2)->deletePreset(id.indexElt);
        else
            _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->setHidden(true);
    }break;
    case elementInstSmpl:{
        // Propagation aux mods associés
        EltID id2(elementInstSmplMod, id.indexSf2, id.indexElt, id.indexElt2, 0);
        std::vector<Modulator*> mods = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivision(id.indexElt2)->getMods().values();
        for (int i = mods.size() - 1; i >= 0; i--)
        {
            Modulator * mod = mods[i];
            id2.indexMod = mod->_id;
            if (permanently || !mod->isHidden())
                this->remove(id2, permanently, storeAction, message);
        }

        // Suppression des gens
        supprGenAndStore(id, storeAction);

        // Delete or hide the InstSmpl?
        if (permanently)
            _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->deleteDivision(id.indexElt2);
        else
            _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivision(id.indexElt2)->setHidden(true);
    }break;
    case elementPrstInst:{
        // Propagation aux mods associés
        EltID id2(elementPrstInstMod, id.indexSf2, id.indexElt, id.indexElt2, 0);
        std::vector<Modulator*> mods = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivision(id.indexElt2)->getMods().values();
        for (int i = mods.size() - 1; i >= 0; i--)
        {
            Modulator * mod = mods[i];
            id2.indexMod = mod->_id;
            if (permanently || !mod->isHidden())
                this->remove(id2, permanently, storeAction, message);
        }

        // Suppression des gens
        supprGenAndStore(id, storeAction);

        // Delete or hide the PrstInst?
        if (permanently)
            _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->deleteDivision(id.indexElt2);
        else
            _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivision(id.indexElt2)->setHidden(true);
    }break;
    case elementInstMod: case elementPrstMod: case elementInstSmplMod: case elementPrstInstMod: case elementSf2Mod:{
        // suppression d'un mod
        Division *bag = nullptr;
        switch (id.typeElement)
        {
        case elementSf2Mod:
            bag = _soundfonts->getSoundfont(id.indexSf2)->getDefaultModulatorDivision();
            break;
        case elementInstMod:
            // d'un instrument
            bag = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getGlobalDivision();
            break;
        case elementPrstMod:
            // d'un preset
            bag = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getGlobalDivision();
            break;
        case elementInstSmplMod:
            // d'un sample lié à un instrument
            bag = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivision(id.indexElt2);
            break;
        case elementPrstInstMod:
            // d'un instrument lié à un prst
            bag = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivision(id.indexElt2);
            break;
        default:
            break;
        }

        // If the destination of a modulator is the modulator to delete, remove the link
        for (Modulator * mod : bag->getMods().values())
        {
            if (mod->_data.destOper - 32768 == id.indexMod)
            {
                EltID id2 = id;
                id2.indexMod = mod->_id;
                AttributeValue value;
                value.dwValue = 0;
                this->set(id2, champ_sfModDestOper, value);
            }
        }

        // Delete or hide the mod
        if (permanently)
            bag->deleteMod(id.indexMod);
        else
            bag->getMod(id.indexMod)->setHidden(true);
    }break;
    default:
        return 1;
    }

    // Create and store the action
    if (storeAction)
    {
        Action *action = new Action();
        action->typeAction = Action::TypeRemoval;
        action->id = id;
        this->_undoRedo->add(action);
    }

    return 0;
}

void SoundfontManager::supprGenAndStore(EltID id, int storeAction)
{
    Division *division = nullptr;
    switch (id.typeElement)
    {
    case elementInst:
        division = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getGlobalDivision();
        break;
    case elementPrst:
        division = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getGlobalDivision();
        break;
    case elementInstSmpl:
        division = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivision(id.indexElt2);
        break;
    case elementPrstInst:
        division = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivision(id.indexElt2);
        break;
    default:
        return;
    }

    for (int i = 0; i < champ_endOper; i++)
    {
        if (division->isSet((AttributeType)i))
        {
            // Create and store an action
            if (storeAction)
            {
                Action * action = new Action();
                action->typeAction = Action::TypeChangeToDefault;
                action->id = id;
                action->champ = (AttributeType)i;
                action->vOldValue = division->getGen((AttributeType)i);
                _undoRedo->add(action);
            }

            division->resetGen((AttributeType)i);
        }
    }
}

int SoundfontManager::set(EltID id, AttributeType champ, AttributeValue value)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    if (!this->isValid(id))
        return 1;
    bool storeAction = true;

    AttributeValue oldValue;
    oldValue.wValue = 0;
    int defaultValue = 0;

    // Type d'élément à modifier
    switch (id.typeElement)
    {
    case elementSf2:{
        // Modification d'un SF2
        Soundfont *tmp = _soundfonts->getSoundfont(id.indexSf2);
        switch (champ)
        {
        case champ_IFIL:
            oldValue.sfVerValue = tmp->_IFIL;
            tmp->_IFIL = value.sfVerValue; break;
        case champ_IVER:
            oldValue.sfVerValue = tmp->_IVER;
            tmp->_IVER = value.sfVerValue; break;
        case champ_wBpsInit:
            oldValue.wValue = tmp->_wBpsInit;
            tmp->_wBpsInit = value.wValue; break;
        case champ_wBpsSave:
            oldValue.wValue = tmp->_wBpsSave;
            tmp->_wBpsSave = value.wValue; break;
        case champ_customDefaultMods:
            oldValue.wValue = tmp->hasCustomDefaultModulators() ? 1 : 0;
            tmp->setCustomDefaultModulators(value.wValue != 0); break;
        default:
            break;
        }
    }break;
    case elementSmpl:{
        // Modification d'un sample
        Smpl *tmp = _soundfonts->getSoundfont(id.indexSf2)->getSample(id.indexElt);
        switch (champ)
        {
        case champ_dwStart16:
            oldValue.dwValue = tmp->_sound.getUInt32(champ_dwStart16);
            tmp->_sound.set(champ_dwStart16, value); break;
        case champ_dwStart24:
            oldValue.dwValue = tmp->_sound.getUInt32(champ_dwStart24);
            tmp->_sound.set(champ_dwStart24, value); break;
        case champ_dwLength:
            oldValue.dwValue = tmp->_sound.getUInt32(champ_dwLength);
            tmp->_sound.set(champ_dwLength, value); break;
        case champ_dwStartLoop:
            oldValue.dwValue = tmp->_sound.getUInt32(champ_dwStartLoop);
            tmp->_sound.set(champ_dwStartLoop, value); break;
        case champ_dwEndLoop:
            oldValue.dwValue = tmp->_sound.getUInt32(champ_dwEndLoop);
            tmp->_sound.set(champ_dwEndLoop, value); break;
        case champ_dwSampleRate:
            oldValue.dwValue = tmp->_sound.getUInt32(champ_dwSampleRate);
            tmp->_sound.set(champ_dwSampleRate, value); break;
        case champ_byOriginalPitch:
            oldValue.bValue = tmp->_sound.getUInt32(champ_byOriginalPitch);
            tmp->_sound.set(champ_byOriginalPitch, value);
            _parameterForCustomizingKeyboardChanged = true;
            break;
        case champ_chPitchCorrection:
            oldValue.cValue = tmp->_sound.getInt32(champ_chPitchCorrection);
            tmp->_sound.set(champ_chPitchCorrection, value); break;
        case champ_wSampleLink:
            oldValue.wValue = tmp->_wSampleLink;
            tmp->_wSampleLink = value.wValue; break;
        case champ_sfSampleType:
            oldValue.sfLinkValue = tmp->_sfSampleType;
            tmp->_sfSampleType = value.sfLinkValue; break;
        case champ_bpsFile:
            oldValue.wValue = tmp->_sound.getUInt32(champ_bpsFile);
            tmp->_sound.set(champ_bpsFile, value); break;
        case champ_wChannel:
            oldValue.wValue = tmp->_sound.getUInt32(champ_wChannel);
            tmp->_sound.set(champ_wChannel, value); break;
        case champ_wChannels:
            oldValue.wValue = tmp->_sound.getUInt32(champ_wChannels);
            tmp->_sound.set(champ_wChannels, value); break;
        default:
            break;
        }
    }break;
    case elementInst:{
        // Update an instrument
        InstPrst *tmp = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt);
        switch (champ)
        {
        case champ_mute:
            storeAction = false;
            break;
        case champ_alwaysPlayed:
            tmp->setAlwaysPlay(value.bValue > 0);
            storeAction = false;
            break;
        default:
            if (!tmp->getGlobalDivision()->isSet(champ))
                defaultValue = 1;
            oldValue = tmp->getGlobalDivision()->getGen(champ);
            tmp->getGlobalDivision()->setGen(champ, value);
            if (champ == champ_overridingRootKey || champ == champ_keyRange)
                _parameterForCustomizingKeyboardChanged = true;
            break;
        }
    }break;
    case elementPrst:{
        // Update a preset
        InstPrst *tmp = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt);
        switch (champ)
        {
        case champ_wPreset: case champ_wBank:
            oldValue.wValue = tmp->getExtraField(champ);
            tmp->setExtraField(champ, value.wValue);
            break;
        case champ_dwLibrary: case champ_dwGenre: case champ_dwMorphology:
            oldValue.dwValue = tmp->getExtraField(champ);
            tmp->setExtraField(champ, value.dwValue);
            break;
        case champ_mute:
            storeAction = false;
            break;
        case champ_alwaysPlayed:
            tmp->setAlwaysPlay(value.bValue > 0);
            storeAction = false;
            break;
        default:
            if (!tmp->getGlobalDivision()->isSet(champ))
                defaultValue = 1;
            oldValue = tmp->getGlobalDivision()->getGen(champ);
            tmp->getGlobalDivision()->setGen(champ, value);
            if (champ == champ_overridingRootKey || champ == champ_keyRange)
                _parameterForCustomizingKeyboardChanged = true;
            break;
        }
    }break;
    case elementInstSmpl:{
        // Modification of a sample linked to an instrument
        Division *tmp = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivision(id.indexElt2);
        switch (champ)
        {
        case champ_mute:
            tmp->setMute(value.bValue > 0);
            storeAction = false;
            break;
        case champ_alwaysPlayed:
            storeAction = false;
            break;
        default:
            if (!tmp->isSet(champ))
                defaultValue = 1;
            oldValue = tmp->getGen(champ);
            tmp->setGen(champ, value);
            if (champ == champ_overridingRootKey || champ == champ_keyRange)
                _parameterForCustomizingKeyboardChanged = true;
            break;
        }
    }break;
    case elementPrstInst:{
        // Modification of an instrument linked to a preset
        Division *tmp = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivision(id.indexElt2);
        switch (champ)
        {
        case champ_mute:
            tmp->setMute(value.bValue > 0);
            storeAction = false;
            break;
        case champ_alwaysPlayed:
            storeAction = false;
            break;
        default:
            if (!tmp->isSet(champ))
                defaultValue = 1;
            oldValue = tmp->getGen(champ);
            tmp->setGen(champ, value);
            if (champ == champ_overridingRootKey || champ == champ_keyRange)
                _parameterForCustomizingKeyboardChanged = true;
        }
    }break;
    case elementInstMod: case elementPrstMod: case elementInstSmplMod: case elementPrstInstMod: case elementSf2Mod:{
        // Update a mod
        Modulator *tmp = nullptr;
        switch (id.typeElement)
        {
        case elementSf2Mod:
            tmp = _soundfonts->getSoundfont(id.indexSf2)->getDefaultModulatorDivision()->getMod(id.indexMod); break;
        case elementInstMod:
            tmp = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getGlobalDivision()->getMod(id.indexMod); break;
        case elementPrstMod:
            tmp = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getGlobalDivision()->getMod(id.indexMod); break;
        case elementInstSmplMod:
            tmp = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivision(id.indexElt2)->getMod(id.indexMod); break;
        case elementPrstInstMod:
            tmp = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivision(id.indexElt2)->getMod(id.indexMod); break;
        default:
            break;
        }

        switch (champ)
        {
        case champ_sfModSrcOper:
            oldValue.sfModValue = tmp->_data.srcOper;
            tmp->_data.srcOper = value.sfModValue;
            if (value.sfModValue.CC)
                notifyInputModulatorChanged(value.sfModValue.Index, value.sfModValue.isBipolar, value.sfModValue.isDescending);
            break;
        case champ_sfModDestOper:
            oldValue.wValue = tmp->_data.destOper;
            tmp->_data.destOper = value.wValue;
            break;
        case champ_modAmount:
            oldValue.shValue = tmp->_data.amount;
            tmp->_data.amount = value.shValue;
            break;
        case champ_sfModAmtSrcOper:
            oldValue.sfModValue = tmp->_data.amtSrcOper;
            tmp->_data.amtSrcOper = value.sfModValue;
            if (value.sfModValue.CC)
                notifyInputModulatorChanged(value.sfModValue.Index, value.sfModValue.isBipolar, value.sfModValue.isDescending);
            break;
        case champ_sfModTransOper:
            oldValue.sfTransValue = tmp->_data.transOper;
            tmp->_data.transOper = value.sfTransValue;
            break;
        case champ_indexMod:
            oldValue.wValue = tmp->_data.index;
            tmp->_data.index = value.wValue;
            break;
        default:
            break;
        }
    }break;
    default:
        break;
    }

    if (storeAction)
    {
        // Create and store the action
        Action *action = new Action();
        if (defaultValue)
            action->typeAction = Action::TypeChangeFromDefault;
        else
            action->typeAction = Action::TypeUpdate;
        action->id = id;
        action->champ = champ;
        action->vOldValue = oldValue;
        action->vNewValue = value;
        this->_undoRedo->add(action);
    }

    return 0;
}

int SoundfontManager::set(EltID id, AttributeType champ, std::string qStr)
{
    std::string pendingError;
    {
        std::lock_guard<std::recursive_mutex> locker(_mutex);
        if (!this->isValid(id))
            return 1;

        std::string qOldStr = "";

    // Type of element to edit
    switch (id.typeElement)
    {
    case elementSf2:{
        // Editing of a sf2
        Soundfont *tmp = _soundfonts->getSoundfont(id.indexSf2);
        switch (champ)
        {
        case champ_name:
            qOldStr = tmp->_INAM;
            qStr = qStr.substr(0, 256);
            tmp->_INAM = qStr;
            tmp->_nameSort = Utils::toLowerAscii(Utils::removeAccents(tmp->_INAM));
            break;
        case champ_ISNG:
            qOldStr = tmp->_ISNG;
            tmp->_ISNG = qStr.substr(0, 255); break;
        case champ_IROM:
            qOldStr = tmp->_IROM;
            tmp->_IROM = qStr.substr(0, 255); break;
        case champ_ICRD:
            qOldStr = tmp->_ICRD;
            tmp->_ICRD = qStr.substr(0, 255); break;
        case champ_IENG:
            qOldStr = tmp->_IENG;
            tmp->_IENG = qStr.substr(0, 255); break;
        case champ_IPRD:
            qOldStr = tmp->_IPRD;
            tmp->_IPRD = qStr.substr(0, 255); break;
        case champ_ICOP:
            qOldStr = tmp->_ICOP;
            tmp->_ICOP = qStr.substr(0, 255); break;
        case champ_ICMT:
            qOldStr = tmp->_ICMT;
            tmp->_ICMT = qStr.substr(0, 65535); break;
        case champ_ISFT:
            qOldStr = tmp->_ISFT;
            tmp->_ISFT = qStr.substr(0, 255); break;
        case champ_filenameInitial:
            qOldStr = tmp->_fileNameInitial;
            tmp->_fileNameInitial = qStr; break;
        case champ_filenameForData:
            qOldStr = tmp->_fileNameForData;
            tmp->_fileNameForData = qStr; break;
        default:
            break;
        }
    }break;
    case elementSmpl:{
        // Editing of a sample
        qStr = Utils::trim(qStr);
        Smpl *tmp = _soundfonts->getSoundfont(id.indexSf2)->getSample(id.indexElt);
        switch (champ)
        {
        case champ_name:
            qOldStr = tmp->getName();
            qStr = qStr.substr(0, 20);
            tmp->setName(qStr);
            break;
        case champ_filenameForData:
            qOldStr = tmp->_sound.getFileName();
            tmp->_sound.setFileName(qStr);
            if (!tmp->_sound.getError().empty())
                pendingError = tmp->_sound.getError();
            break;
        default:
            break;
        }
    }break;
    case elementInst:{
        qStr = Utils::trim(qStr);
        // Modification d'un instrument
        InstPrst *tmp = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt);
        switch (champ)
        {
        case champ_name:
            // Modification du nom d'un instrument
            qOldStr = tmp->getName();
            qStr = qStr.substr(0, 20);
            tmp->setName(qStr);
            break;
        default:
            break;
        }
    }break;
    case elementPrst:{
        qStr = Utils::trim(qStr);
        // Modification d'un preset
        InstPrst *tmp = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt);
        switch (champ)
        {
        case champ_name:
            // Modification du nom d'un preset
            qOldStr = tmp->getName();
            qStr = qStr.substr(0, 20);
            tmp->setName(qStr);
            break;
        default:
            break;
        }
    }break;
    default:
        break;
    }

    // Create and store the action
    Action *action = new Action();
        action->typeAction = Action::TypeUpdate;
        action->id = id;
        action->champ = champ;
        action->qOldValue = qOldStr;
        action->qNewValue = qStr;
        this->_undoRedo->add(action);
    }

    if (!pendingError.empty())
        notifyErrorEncountered(pendingError);

    return 0;
}

int SoundfontManager::setData(EltID idSmpl, const std::vector<float> &data)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    if (!this->isValid(idSmpl))
        return 1;
    Sound* sound = &_soundfonts->getSoundfont(idSmpl.indexSf2)->getSample(idSmpl.indexElt)->_sound;

    // Create an action for the data
    Action* action = new Action();
    action->id = idSmpl;
    action->champ = champ_sampleData;
    if (sound->isRawDataUnchanged())
    {
        action->typeAction = Action::TypeChangeFromDefault;

        // Store current raw data
        char* rawData;
        uint32_t rawDataLength;
        sound->getRawData(rawData, rawDataLength);

        Action* action2 = new Action();
        action2->typeAction = Action::TypeChangeToDefault;
        action2->id = idSmpl;
        action2->champ = champ_sampleRawData;
        action2->bOldValue = std::vector<uint8_t>(reinterpret_cast<const uint8_t*>(rawData), reinterpret_cast<const uint8_t*>(rawData) + rawDataLength);
        // action2->bNewValue remains empty
        this->_undoRedo->add(action2);
    }
    else
    {
        action->typeAction = Action::TypeUpdate;
        std::vector<float> oldData = sound->getDataFloat(false);
        action->bOldValue = std::vector<uint8_t>(reinterpret_cast<const uint8_t*>(oldData.data()), reinterpret_cast<const uint8_t*>(oldData.data()) + sizeof(float) * oldData.size());
    }

    // Update sample data
    action->bNewValue = std::vector<uint8_t>(reinterpret_cast<const uint8_t*>(data.data()), reinterpret_cast<const uint8_t*>(data.data()) + sizeof(float) * data.size());
    sound->setDataFloat(data);
    this->_undoRedo->add(action);

    return 0;
}

int SoundfontManager::setRawData(EltID idSmpl, const std::vector<uint8_t> &data)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    if (!this->isValid(idSmpl))
        return 1;
    Sound* sound = &_soundfonts->getSoundfont(idSmpl.indexSf2)->getSample(idSmpl.indexElt)->_sound;

    // Create an action for the raw data
    Action* action = new Action();
    action->id = idSmpl;
    action->champ = champ_sampleRawData;
    if (sound->isRawDataUnchanged())
    {
        action->typeAction = Action::TypeUpdate;
        char* rawData;
        uint32_t rawDataLength;
        sound->getRawData(rawData, rawDataLength);
        action->bOldValue = std::vector<uint8_t>(reinterpret_cast<const uint8_t*>(rawData), reinterpret_cast<const uint8_t*>(rawData) + rawDataLength);
    }
    else
    {
        action->typeAction = Action::TypeChangeFromDefault;

        // Store current data
        Action* action2 = new Action();
        action2->typeAction = Action::TypeChangeToDefault;
        action2->id = idSmpl;
        action2->champ = champ_sampleData;
        std::vector<float> oldData = sound->getDataFloat(false);
        action2->bOldValue = std::vector<uint8_t>(reinterpret_cast<const uint8_t*>(oldData.data()), reinterpret_cast<const uint8_t*>(oldData.data()) + sizeof(float) * oldData.size());
        // action2->bNewValue remains empty
        this->_undoRedo->add(action2);
    }

    // Update sample raw data
    action->bNewValue = data;
    sound->setRawData(reinterpret_cast<const char*>(data.data()), static_cast<uint32_t>(data.size()));
    this->_undoRedo->add(action);

    return 0;
}

void SoundfontManager::reset(EltID id, AttributeType champ)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    if (!this->isValid(id))
        return;

    AttributeValue oldValue;
    switch (id.typeElement)
    {
    case elementInst:{
        // Reset an instrument property
        InstPrst *tmp = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt);
        if (!tmp->getGlobalDivision()->isSet(champ))
            return;

        oldValue = tmp->getGlobalDivision()->getGen(champ);
        tmp->getGlobalDivision()->resetGen(champ);
    }break;
    case elementPrst:{
        // Reset a preset property
        InstPrst *tmp = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt);
        if (!tmp->getGlobalDivision()->isSet(champ))
            return;

        oldValue = tmp->getGlobalDivision()->getGen(champ);
        tmp->getGlobalDivision()->resetGen(champ);
    }break;
    case elementInstSmpl:{
        // Reset a property of a sample linked to an instrument
        Division *tmp = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivision(id.indexElt2);
        if (!tmp->isSet(champ))
            return;

        oldValue = tmp->getGen(champ);
        tmp->resetGen(champ);
    }break;
    case elementPrstInst:{
        // Reset a property of an instrument linked to a preset
        Division *tmp = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivision(id.indexElt2);
        if (!tmp->isSet(champ))
            return;

        oldValue = tmp->getGen(champ);
        tmp->resetGen(champ);
    }break;
    default:
        return;
    }

    if (champ == champ_overridingRootKey || champ == champ_keyRange)
        _parameterForCustomizingKeyboardChanged = true;

    // Create and store the action
    Action *action = new Action();
    action->typeAction = Action::TypeChangeToDefault;
    action->id = id;
    action->champ = champ;
    action->vOldValue = oldValue;
    _undoRedo->add(action);
}

void SoundfontManager::simplify(EltID id, AttributeType champ)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    EltID idElement = id;
    if (id.typeElement == elementInst || id.typeElement == elementInstSmpl)
    {
        idElement.typeElement = elementInstSmpl;
        id.typeElement = elementInst;
    }
    else if (id.typeElement == elementPrst || id.typeElement == elementPrstInst)
    {
        idElement.typeElement = elementPrstInst;
        id.typeElement = elementPrst;
    }
    else
        return;

    // Default value
    AttributeValue defaultValue;
    bool hasDefaultValue = this->isSet(id, champ);
    if (hasDefaultValue)
        defaultValue = this->get(id, champ);

    bool withValue = false;
    AttributeValue valeur;
    for (int i : this->getSiblings(idElement))
    {
        idElement.indexElt2 = i;
        if (this->isSet(idElement, champ))
        {
            if (!withValue)
            {
                valeur = this->get(idElement, champ);
                withValue = true;
            }
            else if (valeur.dwValue != this->get(idElement, champ).dwValue)
                return;
        }
        else if (hasDefaultValue)
        {
            if (!withValue)
            {
                valeur = defaultValue;
                withValue = true;
            }
            else if (valeur.dwValue != defaultValue.dwValue)
                return;
        }
        else // Nothing set, return
            return;
    }

    if (withValue)
    {
        for (int i : this->getSiblings(idElement))
        {
            idElement.indexElt2 = i;
            this->reset(idElement, champ);
        }

        // Either reset the global value if the value is the default one, or set the global value
        AttributeValue defValue = Attribute::getDefaultStoredValue(champ, id.typeElement == elementPrst);
        if (defValue.dwValue == valeur.dwValue)
            this->reset(id, champ);
        else
            this->set(id, champ, valeur);
    }
}

int SoundfontManager::display(EltID id)
{
    if (!this->isValid(id, true))
        return 1;

    // Type d'élément à afficher (suite à une suppression non définitive)
    switch (id.typeElement)
    {
    case elementSf2: break;
    case elementSmpl:{
        // affichage d'un sample
        Smpl *tmp = _soundfonts->getSoundfont(id.indexSf2)->getSample(id.indexElt);
        tmp->setHidden(false);
    }break;
    case elementInst:{
        // affichage d'un instrument
        InstPrst *tmp = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt);
        tmp->setHidden(false);
    }break;
    case elementPrst:{
        // affichage d'un preset
        InstPrst *tmp = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt);
        tmp->setHidden(false);
    }break;
    case elementInstSmpl:{
        // affichage d'un sample lié à un instrument
        Division *tmp = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivision(id.indexElt2);
        tmp->setHidden(false);
    }break;
    case elementPrstInst:{
        // affichage d'un instrument lié à un preset
        Division *tmp = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivision(id.indexElt2);
        tmp->setHidden(false);
    }break;
    case elementInstMod:{
        // affichage d'un mod d'un instrument
        Modulator *tmp = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getGlobalDivision()->getMod(id.indexMod);
        tmp->setHidden(false);
    }break;
    case elementPrstMod:{
        // affichage d'un mod d'un preset
        Modulator *tmp = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getGlobalDivision()->getMod(id.indexMod);
        tmp->setHidden(false);
    }break;
    case elementInstSmplMod:{
        // affichage d'un mod d'un sample lié à un instrument
        Modulator *tmp = _soundfonts->getSoundfont(id.indexSf2)->getInstrument(id.indexElt)->getDivision(id.indexElt2)->getMod(id.indexMod);
        tmp->setHidden(false);
    }break;
    case elementPrstInstMod:{
        // affichage d'un mod d'un instrument lié à un preset
        Modulator *tmp = _soundfonts->getSoundfont(id.indexSf2)->getPreset(id.indexElt)->getDivision(id.indexElt2)->getMod(id.indexMod);
        tmp->setHidden(false);
    }break;
    case elementSf2Mod:{
        Modulator *tmp = _soundfonts->getSoundfont(id.indexSf2)->getDefaultModulatorDivision()->getMod(id.indexMod);
        tmp->setHidden(false);
    }break;
    default:
        break;
    }
    return 0;
}

bool SoundfontManager::isValid(EltID &id, bool acceptHidden, bool justCheckParentLevel)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    if (id.typeElement < elementSf2 || id.typeElement > elementSf2Mod)
        return false;

    // First level: sf2, rootSmpl, rootInst, rootPrst
    if (id.typeElement == elementSf2 || id.typeElement == elementRootSmpl ||
            id.typeElement == elementRootInst || id.typeElement == elementRootPrst)
    {
        if (id.indexSf2 < 0 || justCheckParentLevel)
            return true;
    }
    Soundfont *sf2Tmp = _soundfonts->getSoundfont(id.indexSf2);
    if (sf2Tmp == nullptr)
        return false;
    if (id.typeElement == elementSf2 || id.typeElement == elementRootSmpl ||
            id.typeElement == elementRootInst || id.typeElement == elementRootPrst)
        return true;

    // Default modulator of the soundfont
    if (id.typeElement == elementSf2Mod)
    {
        if (id.indexMod < 0 || justCheckParentLevel)
            return true;
        Modulator * mod = sf2Tmp->getDefaultModulatorDivision()->getMod(id.indexMod);
        return mod != nullptr && (!mod->isHidden() || acceptHidden);
    }

    // Second level: smpl, inst, prst
    if (id.typeElement == elementSmpl || id.typeElement == elementInst || id.typeElement == elementPrst)
    {
        if (id.indexElt < 0 || justCheckParentLevel)
            return true;
    }

    // Sample?
    if (id.typeElement == elementSmpl)
    {
        Smpl * smpl = sf2Tmp->getSample(id.indexElt);
        return smpl != nullptr && (!smpl->isHidden() || acceptHidden);
    }

    // Instrument or preset?
    InstPrst * instPrst = nullptr;
    if (id.typeElement == elementInst || id.typeElement == elementInstSmpl ||
            id.typeElement == elementInstMod || id.typeElement == elementInstSmplMod ||
            id.typeElement == elementInstGen || id.typeElement == elementInstSmplGen)
        instPrst = sf2Tmp->getInstrument(id.indexElt);
    else
        instPrst = sf2Tmp->getPreset(id.indexElt);
    if (instPrst == nullptr || (instPrst->isHidden() && !acceptHidden))
        return false;
    if (id.typeElement == elementInst || id.typeElement == elementPrst)
        return true;

    // Higher levels: in the global division or in local division
    if (id.typeElement == elementInstSmpl || id.typeElement == elementInstSmplMod || id.typeElement == elementInstSmplGen ||
            id.typeElement == elementPrstInst || id.typeElement == elementPrstInstMod || id.typeElement == elementPrstInstGen)
    {
        if (id.typeElement == elementInstSmpl || id.typeElement == elementPrstInst)
        {
            if (id.indexElt2 < 0 || justCheckParentLevel)
                return true;
        }
        Division * div = instPrst->getDivision(id.indexElt2);
        if (div == nullptr || (div->isHidden() && !acceptHidden))
            return false;
        if (id.typeElement == elementInstSmpl || id.typeElement == elementPrstInst)
            return true;

        // Last level: mod or gen
        if (id.indexMod < 0 || justCheckParentLevel)
            return true;

        // Check mods?
        if (id.typeElement == elementInstSmplMod || id.typeElement == elementPrstInstMod)
        {
            Modulator * mod = div->getMod(id.indexMod);
            return mod != nullptr && (!mod->isHidden() || acceptHidden);
        }

        // Gens: based on the count only
        int genCount = 0;
        for (int i = 0; i < champ_endOper; i++)
            if (div->isSet((AttributeType)i))
                genCount++;
        return id.indexMod < genCount;
    }
    else if (id.typeElement == elementInstMod || id.typeElement == elementInstGen ||
             id.typeElement == elementPrstMod || id.typeElement == elementPrstGen)
    {
        if (id.indexMod < 0 || justCheckParentLevel)
            return true;
        Division * div = instPrst->getGlobalDivision();

        // Check mods?
        if (id.typeElement == elementInstMod || id.typeElement == elementPrstMod)
        {
            Modulator * mod = div->getMod(id.indexMod);
            return mod != nullptr && (!mod->isHidden() || acceptHidden);
        }

        // Gens: based on the count only
        int genCount = 0;
        for (int i = 0; i < champ_endOper; i++)
            if (div->isSet((AttributeType)i))
                genCount++;
        return id.indexMod < genCount;
    }

    // Not possible to be here
    return false;
}

void SoundfontManager::firstAvailablePresetBank(EltID id, int &nBank, int &nPreset)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    if (nBank != -1 && nPreset != -1)
    {
        // bank et preset par défaut disponibles ?
        if (isAvailable(id, nBank, nPreset))
            return;
    }
    nBank = -2;
    nPreset = -1;
    int nBankParcours = 0;
    int nPresetParcours = 0;
    do
    {
        if (isAvailable(id, nBankParcours, nPresetParcours))
        {
            nBank = nBankParcours;
            nPreset = nPresetParcours;
        }
        else
        {
            nPresetParcours++;
            if (nPresetParcours > 127)
            {
                nPresetParcours = 0;
                nBankParcours++;
                if (nBankParcours > 127)
                    nBank = -1;
            }
        }
    }
    while (nBank == -2);
}

int SoundfontManager::closestAvailablePreset(EltID id, uint16_t wBank, uint16_t wPreset)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    return ISoundfontBuilder::findClosestAvailablePreset(wPreset, [this, id, wBank](int preset) {
        return isAvailable(id, wBank, static_cast<uint16_t>(preset));
    });
}

bool SoundfontManager::isAvailable(EltID id, uint16_t wBank, uint16_t wPreset)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    id.typeElement = elementPrst;
    for (int i : this->getSiblings(id))
    {
        id.indexElt = i;
        if (this->get(id, champ_wBank).wValue == wBank &&
                this->get(id, champ_wPreset).wValue == wPreset)
            return false;
    }
    return true;
}

int SoundfontManager::sortDivisions(EltID id1, EltID id2, int sortType)
{
    int result = 0;

    switch (sortType)
    {
    case 1:
        // Sort by velocity, by key, alphabetically
        if ((result = compareVelocity(id1, id2)) == 0)
            if ((result = compareKey(id1, id2)) == 0)
                result = compareName(id1, id2);
        break;
    case 2:
        // Sort alphabetically, by key, by velocity
        if ((result = compareName(id1, id2)) == 0)
            if ((result = compareKey(id1, id2)) == 0)
                result = compareVelocity(id1, id2);
        break;
    case 3:
        // Sort by id
        if (id1.indexElt2 < id2.indexElt2)
            result = -1;
        else if (id1.indexElt2 > id2.indexElt2)
            result = 1;
        break;
    default:
        // Sort by key, by velocity, alphabetically
        if ((result = compareKey(id1, id2)) == 0)
            if ((result = compareVelocity(id1, id2)) == 0)
                result = compareName(id1, id2);
        break;
    }

    return result;
}

int SoundfontManager::compareKey(EltID idDiv1, EltID idDiv2)
{
    int lKey1 = this->get(idDiv1, champ_keyRange).rValue.byLo;
    int lKey2 = this->get(idDiv2, champ_keyRange).rValue.byLo;
    if (lKey1 != lKey2)
        return (lKey1 < lKey2) ? -1 : 1;
    return 0;
}

int SoundfontManager::compareVelocity(EltID idDiv1, EltID idDiv2)
{
    int lVel1 = this->get(idDiv1, champ_velRange).rValue.byLo;
    int lVel2 = this->get(idDiv2, champ_velRange).rValue.byLo;
    if (lVel1 != lVel2)
        return (lVel1 < lVel2) ? -1 : 1;
    return 0;
}

int SoundfontManager::compareName(EltID idDiv1, EltID idDiv2)
{
    AttributeType champId = (idDiv1.typeElement == elementInstSmpl ? champ_sampleID : champ_instrument);
    ElementType divisionType = (idDiv1.typeElement == elementInstSmpl ? elementSmpl : elementInst);
    std::string name1 = this->getQstr(EltID(divisionType, idDiv1.indexSf2, this->get(idDiv1, champId).wValue), champ_nameSort);
    std::string name2 = this->getQstr(EltID(divisionType, idDiv2.indexSf2, this->get(idDiv2, champId).wValue), champ_nameSort);
    if (name1 != name2)
        return Utils::naturalOrder(name1, name2);
    return 0;
}

void SoundfontManager::loadAllSamples(int sf2Index)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);

    // Browse all samples
    for (Smpl * smplTmp : _soundfonts->getSoundfont(sf2Index)->getSamples().values())
    {
        // And load data in RAM if it's not hidden
        if (!smplTmp->isHidden())
            smplTmp->_sound.loadSample();
    }
}

void SoundfontManager::setSoundfontVersion(int sf2Index, bool isSf3)
{
    EltID id(elementSf2, sf2Index);
    bool isCurrentlySf3 = this->get(id, champ_IFIL).sfVerValue.wMajor == 3;
    if (isSf3 == isCurrentlySf3)
        return;

    AttributeValue value;
    if (isSf3)
    {
        // Compression is possible in soundfont version 3.00, with a bit depth of 16
        value.sfVerValue.wMajor = 3;
        value.sfVerValue.wMinor = 0;
        this->set(id, champ_IFIL, value);
        value.wValue = 16;
        this->set(id, champ_wBpsSave, value);
    }
    else
    {
        // No compression: soundfont version 2.04
        value.sfVerValue.wMajor = 2;
        value.sfVerValue.wMinor = 4;
        this->set(id, champ_IFIL, value);
    }
}

void SoundfontManager::customizeDefaultModulators(int sf2Index, bool isCustom)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    EltID id(elementSf2, sf2Index);
    if (!this->isValid(id) || (this->get(id, champ_customDefaultMods).wValue != 0) == isCustom)
        return;

    // The list is not read by the synth while it changes
    AttributeValue value;
    value.wValue = 0;
    this->set(id, champ_customDefaultMods, value);

    EltID idMod(elementSf2Mod, sf2Index);
    for (int i : this->getSiblings(idMod))
    {
        idMod.indexMod = i;
        this->remove(idMod);
    }
    if (!isCustom)
        return;

    // Start with the default modulators of the sf2 format
    int number;
    const ModulatorData * modulators = ModulatorData::getDefaultModulators(CoreSettings::modulatorVelToFilterType(), number);
    for (int i = 0; i < number; i++)
    {
        idMod.indexMod = this->add(idMod);
        value.sfModValue = modulators[i].srcOper;
        this->set(idMod, champ_sfModSrcOper, value);
        value.wValue = modulators[i].destOper;
        this->set(idMod, champ_sfModDestOper, value);
        value.shValue = modulators[i].amount;
        this->set(idMod, champ_modAmount, value);
        value.sfModValue = modulators[i].amtSrcOper;
        this->set(idMod, champ_sfModAmtSrcOper, value);
        value.sfTransValue = modulators[i].transOper;
        this->set(idMod, champ_sfModTransOper, value);
    }
    value.wValue = 1;
    this->set(id, champ_customDefaultMods, value);
}

std::vector<ModulatorData> SoundfontManager::getDefaultModulators(int sf2Index)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    std::vector<ModulatorData> result;
    EltID id(elementSf2, sf2Index);
    if (this->isValid(id) && this->get(id, champ_customDefaultMods).wValue != 0)
    {
        for (Modulator * modulator : _soundfonts->getSoundfont(sf2Index)->getDefaultModulatorDivision()->getMods().values())
            if (!modulator->isHidden())
                result.push_back(modulator->_data);
    }
    else
    {
        int number;
        const ModulatorData * modulators = ModulatorData::getDefaultModulators(CoreSettings::modulatorVelToFilterType(), number);
        for (int i = 0; i < number; i++)
            result.push_back(modulators[i]);
    }
    return result;
}

void SoundfontManager::moveDefaultModulatorsToInstruments(int sf2Index)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    EltID idSf2(elementSf2, sf2Index);
    if (!this->isValid(idSf2) || this->get(idSf2, champ_customDefaultMods).wValue == 0)
        return;

    // Default modulators of the sf2 format in its 3 versions, so that every synthesizer plays the same
    std::vector<ModulatorData> ownList = this->getDefaultModulators(sf2Index);
    std::vector<std::vector<ModulatorData> > formatLists;
    for (int type = 0; type < 3; type++)
    {
        int number;
        const ModulatorData * modulators = ModulatorData::getDefaultModulators(type, number);
        std::vector<ModulatorData> formatList;
        for (int i = 0; i < number; i++)
            formatList.push_back(modulators[i]);
        formatLists.push_back(formatList);
    }

    // Modulators added to the global division of each instrument
    EltID idInst(elementInst, sf2Index);
    for (int i : this->getSiblings(idInst))
    {
        EltID idMod(elementInstMod, sf2Index, i);
        std::vector<ModulatorData> globalModulators;
        for (int j : this->getSiblings(idMod))
        {
            idMod.indexMod = j;
            globalModulators.push_back(this->getModulator(idMod));
        }

        std::vector<ModulatorData> modulators;
        for (const std::vector<ModulatorData> &formatList : formatLists)
            for (const ModulatorData &modulator : getDefaultModulatorCompensation(ownList, formatList, globalModulators))
                if (!vecContains(modulators, modulator))
                    modulators.push_back(modulator);
        for (const ModulatorData &modulator : modulators)
            this->addModulator(idMod, modulator);
    }

    // Back to the default modulators of the sf2 format
    this->customizeDefaultModulators(sf2Index, false);
}

int SoundfontManager::groupCommonModulatorsAsDefaults(int sf2Index)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    EltID idSf2(elementSf2, sf2Index);
    EltID idInst(elementInst, sf2Index);
    if (!this->isValid(idSf2))
        return 0;
    std::vector<int> instruments = this->getSiblings(idInst);

    // Modulators of the global division of each instrument that can be grouped: not linked, not the target of a link
    // (an identical modulator being then excluded too), the last one being kept if a modulator is repeated (as in the
    // synth). The common ones have the same sources, destination, transform and amount everywhere.
    std::vector<ModulatorData> common;
    for (int n = 0; n < instruments.size(); n++)
    {
        EltID idMod(elementInstMod, sf2Index, instruments[n]);
        std::vector<ModulatorData> modulators, excluded;
        std::vector<int> targets;
        for (int j : this->getSiblings(idMod))
        {
            idMod.indexMod = j;
            ModulatorData modulator = this->getModulator(idMod);
            modulators.push_back(modulator);
            if (modulator.destOper >= 32768)
                targets.push_back(modulator.destOper - 32768);
        }
        std::vector<ModulatorData> candidates;
        for (const ModulatorData &modulator : modulators)
        {
            if (modulator.destOper >= 32768 || (!modulator.srcOper.CC && modulator.srcOper.Index == GC_link) ||
                vecContains(targets, static_cast<int>(modulator.index)))
                excluded.push_back(modulator);
            int index = vecIndexOf(candidates, modulator);
            if (index == -1)
                candidates.push_back(modulator);
            else
                candidates[index] = modulator;
        }
        for (int k = static_cast<int>(candidates.size()) - 1; k >= 0; k--)
            if (vecContains(excluded, candidates[k]))
                candidates.erase(candidates.begin() + k);

        if (n == 0)
            common = candidates;
        else
        {
            for (int k = static_cast<int>(common.size()) - 1; k >= 0; k--)
            {
                int index = vecIndexOf(candidates, common[k]);
                if (index == -1 || candidates[index].amount != common[k].amount)
                    common.erase(common.begin() + k);
            }
        }
        if (common.empty())
            return 0;
    }
    if (common.empty())
        return 0;

    // Own list of default modulators (starting with the current ones if it didn't exist), changed by the common
    // modulators: amount replaced, modulator added, or removed if the common amount is 0
    this->customizeDefaultModulators(sf2Index, true);
    AttributeValue value;
    for (const ModulatorData &modulator : common)
    {
        bool found = false;
        EltID idDefault(elementSf2Mod, sf2Index);
        for (int j : this->getSiblings(idDefault))
        {
            idDefault.indexMod = j;
            if (!(this->getModulator(idDefault) == modulator))
                continue;
            if (modulator.amount == 0 || found)
                this->remove(idDefault);
            else
            {
                value.shValue = modulator.amount;
                this->set(idDefault, champ_modAmount, value);
            }
            found = true;
        }
        if (!found && modulator.amount != 0)
            this->addModulator(idDefault, modulator);
    }

    // Removed from the instruments
    for (int i : instruments)
    {
        EltID idMod(elementInstMod, sf2Index, i);
        for (int j : this->getSiblings(idMod))
        {
            idMod.indexMod = j;
            if (vecContains(common, this->getModulator(idMod)))
                this->remove(idMod);
        }
    }

    return common.size();
}

std::vector<ModulatorData> SoundfontManager::getDefaultModulatorCompensation(const std::vector<ModulatorData> &sourceDefaults,
                                                                        const std::vector<ModulatorData> &destDefaults,
                                                                        const std::vector<ModulatorData> &globalModulators)
{
    // A modulator of the global division replaces an identical default modulator in both soundfonts: nothing to do.
    // Otherwise, the amount of a default modulator missing in a list is 0. When the amounts differ, a copy of the
    // modulator with the amount of the source is added (0 disabling a default modulator of the destination).
    // Linked modulators are not compensated.
    auto isLinked = [](const ModulatorData &modulator) {
        return modulator.destOper >= 32768 || (!modulator.srcOper.CC && modulator.srcOper.Index == GC_link);
    };
    auto amountIn = [](const std::vector<ModulatorData> &modulators, const ModulatorData &modulator) {
        for (int idx = static_cast<int>(modulators.size()) - 1; idx >= 0; --idx)
        {
            if (modulators[idx] == modulator)
                return static_cast<int>(modulators[idx].amount);
        }
        return 0;
    };

    std::vector<ModulatorData> result;
    std::vector<ModulatorData> candidates = sourceDefaults;
    candidates.insert(candidates.end(), destDefaults.begin(), destDefaults.end());
    for (ModulatorData modulator : candidates)
    {
        if (isLinked(modulator) || vecContains(globalModulators, modulator) || vecContains(result, modulator))
            continue;
        int sourceAmount = amountIn(sourceDefaults, modulator);
        if (sourceAmount == amountIn(destDefaults, modulator))
            continue;
        modulator.amount = static_cast<int16_t>(sourceAmount);
        modulator.index = 0;
        result.push_back(modulator);
    }
    return result;
}

ModulatorData SoundfontManager::getModulator(EltID idMod)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    ModulatorData modulator;
    modulator.srcOper = this->get(idMod, champ_sfModSrcOper).sfModValue;
    modulator.amtSrcOper = this->get(idMod, champ_sfModAmtSrcOper).sfModValue;
    modulator.destOper = this->get(idMod, champ_sfModDestOper).wValue;
    modulator.transOper = this->get(idMod, champ_sfModTransOper).sfTransValue;
    modulator.amount = this->get(idMod, champ_modAmount).shValue;
    modulator.index = static_cast<uint16_t>(idMod.indexMod);
    return modulator;
}

int SoundfontManager::addModulator(EltID idMod, const ModulatorData &modulator)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    idMod.indexMod = this->add(idMod);
    if (idMod.indexMod < 0)
        return -1;
    AttributeValue value;
    value.sfModValue = modulator.srcOper;
    this->set(idMod, champ_sfModSrcOper, value);
    value.sfModValue = modulator.amtSrcOper;
    this->set(idMod, champ_sfModAmtSrcOper, value);
    value.wValue = modulator.destOper;
    this->set(idMod, champ_sfModDestOper, value);
    value.sfTransValue = modulator.transOper;
    this->set(idMod, champ_sfModTransOper, value);
    value.shValue = modulator.amount;
    this->set(idMod, champ_modAmount, value);
    return idMod.indexMod;
}

std::map<int, int> SoundfontManager::getDuplicateSamples(int sf2Index)
{
    std::lock_guard<std::recursive_mutex> locker(_mutex);
    std::map<int, int> duplicates;
    Soundfont * soundfont = _soundfonts->getSoundfont(sf2Index);
    if (soundfont == nullptr)
        return duplicates;
    const IndexedElementList<Smpl *> &samples = soundfont->getSamples();

    // Samples that can be compared: visible and not in a ROM
    auto isComparable = [&samples](int index) {
        if (index < 0 || index >= samples.indexCount())
            return false;
        Smpl * smpl = samples.atIndex(index);
        return smpl != nullptr && !smpl->isHidden() && smpl->_sfSampleType != linkInvalid && (smpl->_sfSampleType & 0x8000) == 0;
    };

    // Configuration of a sample, compared first since it is cheaper than the data
    auto getConfiguration = [](Smpl * smpl) {
        // The length of compressed data is not known without decompressing them
        uint32_t length = smpl->_sound.isRawDataUnchanged() ? 0 : smpl->_sound.getUInt32(champ_dwLength);
        std::ostringstream oss;
        oss << static_cast<int>(smpl->_sfSampleType) << ' ' << length << ' '
            << smpl->_sound.getUInt32(champ_dwSampleRate) << ' '
            << smpl->_sound.getUInt32(champ_dwStartLoop) << ' ' << smpl->_sound.getUInt32(champ_dwEndLoop) << ' '
            << smpl->_sound.getUInt32(champ_byOriginalPitch) << ' ' << smpl->_sound.getInt32(champ_chPitchCorrection);
        return oss.str();
    };

    // Group the samples by configuration
    // A stereo sample is compared along with its linked sample, the link being valid in both directions
    std::map<int, int> linkedIndexes; // -1 for a mono sample
    std::map<std::string, std::vector<int> > groups;
    for (int i = 0; i < samples.indexCount(); i++)
    {
        if (!isComparable(i))
            continue;

        Smpl * smpl = samples.atIndex(i);
        std::string configuration = getConfiguration(smpl);
        int linkedIndex = -1;
        if (smpl->_sfSampleType != monoSample)
        {
            linkedIndex = smpl->_wSampleLink;
            if (linkedIndex == i || !isComparable(linkedIndex) || samples.atIndex(linkedIndex)->_sfSampleType == monoSample ||
                samples.atIndex(linkedIndex)->_wSampleLink != i)
                continue;
            configuration += "|" + getConfiguration(samples.atIndex(linkedIndex));
        }
        linkedIndexes[i] = linkedIndex;
        groups[configuration].push_back(i);
    }

    // Within each group, gather the samples having the same data
    for (const auto &groupEntry : groups)
    {
        const std::vector<int> &group = groupEntry.second;
        if (group.size() < 2)
            continue;

        std::map<std::string, std::vector<int> > identicalSamples;
        for (int i : group)
        {
            std::string hash = samples.atIndex(i)->_sound.getDataHash();
            if (!hash.empty() && linkedIndexes[i] != -1)
            {
                std::string linkedHash = samples.atIndex(linkedIndexes[i])->_sound.getDataHash();
                hash = linkedHash.empty() ? std::string() : hash + linkedHash;
            }
            if (!hash.empty())
                identicalSamples[hash].push_back(i);
        }

        // Each sample is a duplicate of the identical sample immediately before
        // A stereo pair is positioned by the first index of its samples
        for (const auto &identicalEntry : identicalSamples)
        {
            const std::vector<int> &list = identicalEntry.second;
            std::vector<std::pair<int, int> > positions; // Position, index
            for (int i : list)
                positions.push_back(std::pair<int, int>(linkedIndexes[i] == -1 ? i : std::min(i, linkedIndexes[i]), i));
            std::sort(positions.begin(), positions.end());

            for (int j = 1; j < positions.size(); j++)
            {
                for (int k = j - 1; k >= 0; k--)
                {
                    if (positions[k].first < positions[j].first)
                    {
                        duplicates[positions[j].second] = positions[k].second;
                        break;
                    }
                }
            }
        }
    }

    return duplicates;
}
