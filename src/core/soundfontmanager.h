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

#ifndef SOUNDFONTMANAGER_H
#define SOUNDFONTMANAGER_H

#include "sound.h"
#include "basetypes.h"
#include <algorithm>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

class Action;
class ActionManager;
class Soundfonts;
class TreeModel;
class SoloManager;

class ISoundfontListener
{
public:
    virtual ~ISoundfontListener() = default;
    virtual void onEditingDone(const std::string & /*editingSource*/, const std::vector<int> & /*sf2Indexes*/) {}
    virtual void onSoundfontLoaded(int /*indexSf2*/) {}
    virtual void onSoundfontClosed(int /*indexSf2*/) {}
    virtual void onInputModulatorChanged(int /*controllerNumber*/, bool /*isBipolar*/, bool /*isDescending*/) {}
    virtual void onParameterForCustomizingKeyboardChanged() {}
    virtual void onErrorEncountered(const std::string & /*text*/) {}
};

class SoundfontManager
{
public:
    static SoundfontManager * getInstance();
    static void kill();
    ~SoundfontManager();
    TreeModel * getModel(int indexSf2);

    void addListener(ISoundfontListener * listener);
    void removeListener(ISoundfontListener * listener);

    // Add / delete data
    int add(EltID id);
    void remove(EltID id, int *message = nullptr);

    // Get / set properties
    bool isSet(EltID id, AttributeType champ);
    AttributeValue get(EltID id, AttributeType champ);
    std::string getQstr(EltID id, AttributeType champ);
    Sound * getSound(EltID id);
    std::vector<float> getDataFloat(EltID idSmpl);
    int set(EltID id, AttributeType champ, AttributeValue value);
    int set(EltID id, AttributeType champ, std::string qStr);
    int setData(EltID idSmpl, const std::vector<float> &data);
    int setRawData(EltID idSmpl, const std::vector<uint8_t> &data);
    void reset(EltID id, AttributeType champ);
    void simplify(EltID id, AttributeType champ);

    // Brother index list of ID (id included)
    std::vector<int> getSiblings(EltID &id);

    // Action management
    void endEditing(const std::string &editingSource);
    void clearNewEditing(); // Keep the changes but don't make an undo
    void revertNewEditing(); // Does not keep the changes
    bool isUndoable(int indexSf2);
    bool isRedoable(int indexSf2);
    void undo(int indexSf2);
    void redo(int indexSf2);

    // Version management
    void markAsSaved(int indexSf2);
    bool isEdited(int indexSf2);

    // Soundfonts loaded without tab by the soundfont explorer (scan, elements played), hidden in the lists of open
    // soundfonts. A temporary soundfont becomes a regular one when a tab is opened with it.
    void setTemporary(int indexSf2, bool isTemporary);
    bool isTemporary(int indexSf2);

    // Find if an ID is valid (allowing or not browing in hidden ID, not allowed by default)
    bool isValid(EltID &id, bool acceptHidden = false, bool justCheckParentLevel = false);

    // Availability of banks / presets
    void firstAvailablePresetBank(EltID id, int &nBank, int &nPreset);
    int closestAvailablePreset(EltID id, uint16_t wBank, uint16_t wPreset);
    bool isAvailable(EltID id, uint16_t wBank, uint16_t wPreset);

    // Access to the solo manager
    SoloManager * solo() { return _solo; }

    // Create a notification about a new soundfont that has been loaded
    void emitNewSoundfontLoaded(int sf2Index);

    // Get the division order
    // Sort type: 0: key, 1: velocity, 2: name
    // Result:
    // * -1 if id1 should be before id2,
    // * 0 if equals,
    // * 1 if id1 should be after id2
    int sortDivisions(EltID id1, EltID id2, int sortType);

    // Get all data + mutex (for the synth)
    Soundfonts * getSoundfonts() { return _soundfonts; }
    std::recursive_mutex * getMutex() { return &_mutex; }

    // Load all samples in RAM
    void loadAllSamples(int sf2Index);

    // Set the soundfont version 3.00 (compression allowed, 16 bits) or 2.04 (no compression) if needed
    void setSoundfontVersion(int sf2Index, bool isSf3);

    // Default modulators of a soundfont (elementSf2Mod, saved in a DMOD chunk). A soundfont has its own list once it is
    // customized, starting with the default modulators of the sf2 format. Otherwise the list is empty and the default
    // modulators of the sf2 format apply.
    void customizeDefaultModulators(int sf2Index, bool isCustom);

    // Default modulators applying in a soundfont: its own list or the one of the sf2 format
    std::vector<ModulatorData> getDefaultModulators(int sf2Index);

    // Own default modulators of a soundfont moved to the global division of all instruments, the default modulators of
    // the sf2 format applying again. The sound does not change, in every version of the format (velocity to filter
    // cutoff of the version 2.01, 2.04 or none): the file plays the same without reading the DMOD chunk.
    void moveDefaultModulatorsToInstruments(int sf2Index);

    // Modulators having the same amount in the global division of all instruments moved to the default modulators of
    // the soundfont (its own list, created if needed, a modulator with an amount of 0 removing a default modulator).
    // The sound does not change. Return the number of modulators moved.
    int groupCommonModulatorsAsDefaults(int sf2Index);

    // Modulators to add to the global division of an instrument moving from a soundfont whose default modulators are
    // sourceDefaults to a soundfont whose default modulators are destDefaults, so that it sounds the same.
    // globalModulators: modulators already in its global division
    static std::vector<ModulatorData> getDefaultModulatorCompensation(const std::vector<ModulatorData> &sourceDefaults,
                                                                      const std::vector<ModulatorData> &destDefaults,
                                                                      const std::vector<ModulatorData> &globalModulators);

    // Read a modulator, or add one after the others (type elementInstMod, elementPrstMod, elementInstSmplMod,
    // elementPrstInstMod or elementSf2Mod), returning the index of the new modulator
    ModulatorData getModulator(EltID idMod);
    int addModulator(EltID idMod, const ModulatorData &modulator);

    // Find the samples identical to a previous one (configuration and data), stereo samples being compared by pairs
    // Result: index of each duplicated sample => index of the identical sample immediately before
    std::map<int, int> getDuplicateSamples(int sf2Index);

private:
    void onDropId(EltID id);
    void notifyEditingDone(const std::string &editingSource, const std::vector<int> &sf2Indexes);
    void notifySoundfontClosed(int indexSf2);
    void notifyInputModulatorChanged(int controllerNumber, bool isBipolar, bool isDescending);
    void notifyParameterForCustomizingKeyboardChanged();
    void notifyErrorEncountered(const std::string &text);

    SoundfontManager();

    /// Display the element ID
    int display(EltID id);

    /// Delete or hide the element id. Error if the element is used by another
    int remove(EltID id, bool permanently, bool storeAction, int *message = nullptr);

    /// Clear parameters
    void supprGenAndStore(EltID id, int storeAction);

    std::vector<int> undo(const std::vector<Action *> &actions);

    // Division order
    int compareKey(EltID idDiv1, EltID idDiv2);
    int compareVelocity(EltID idDiv1, EltID idDiv2);
    int compareName(EltID idDiv1, EltID idDiv2);

    static SoundfontManager * s_instance;
    Soundfonts * _soundfonts;
    ActionManager * _undoRedo;
    std::recursive_mutex _mutex;
    mutable std::mutex _listenerMutex;
    SoloManager * _solo;
    std::vector<ISoundfontListener *> _listeners;

    bool _parameterForCustomizingKeyboardChanged;
};

#endif // SOUNDFONTMANAGER_H
