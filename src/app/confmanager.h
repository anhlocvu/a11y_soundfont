/***************************************************************************
**                                                                        **
**  Polyphone / a11y soundfont                                            **
**  Copyright (C) 2013-2026 Davy Triponney / a11y soundfont contributors  **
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
***************************************************************************/

#ifndef CONFMANAGER_H
#define CONFMANAGER_H

#include "synthcoreconfig.h"
#include <map>
#include <mutex>
#include <string>
#include <tuple>
#include <vector>

class IConfListener
{
public:
    virtual ~IConfListener() = default;
    virtual void onSoundEngineConfigurationChanged() {}
    virtual void onAudioServerConfigurationChanged() {}
    virtual void onAudioInputConfigurationChanged() {}
    virtual void onKeyMapChanged() {}
    virtual void onKeyboardOctaveChanged() {}
    virtual void onDivisionSortChanged() {}
    virtual void onInterfaceChanged() {}
    virtual void onStereoEditingChanged(bool /*enabled*/) {}
};

/// Persistent INI-backed settings manager (zero Qt dependency).
class ConfManager
{
public:
    enum Section
    {
        SECTION_NONE,
        SECTION_DISPLAY,
        SECTION_AUDIO,
        SECTION_BULK_RENAME,
        SECTION_COLORS,
        SECTION_KEYBOARD,
        SECTION_MIDI,
        SECTION_RECENT_FILES,
        SECTION_SOUND_ENGINE,
        SECTION_TOOLS,
        SECTION_WARNINGS
    };

    static ConfManager * getInstance();
    static void kill();

    explicit ConfManager(std::string iniFilePath = "");
    ~ConfManager();

    void addListener(IConfListener * listener);
    void removeListener(IConfListener * listener);

    void beginBatch();
    void endBatch();

    bool setConfigFile(const std::string &iniFilePath);
    std::string configFile() const;
    bool save() const;
    bool reload();

    // Generic getters/setters
    std::string getString(Section section, const std::string &key, const std::string &defaultValue = "") const;
    std::string getStringSub(Section section, const std::string &subSection, const std::string &key,
                             const std::string &defaultValue = "") const;
    int getInt(Section section, const std::string &key, int defaultValue = 0) const;
    int getIntSub(Section section, const std::string &subSection, const std::string &key, int defaultValue = 0) const;
    double getDouble(Section section, const std::string &key, double defaultValue = 0.0) const;
    double getDoubleSub(Section section, const std::string &subSection, const std::string &key,
                        double defaultValue = 0.0) const;
    bool getBool(Section section, const std::string &key, bool defaultValue = false) const;
    bool getBoolSub(Section section, const std::string &subSection, const std::string &key,
                    bool defaultValue = false) const;

    void setValue(Section section, const std::string &key, const std::string &value);
    void setValueSub(Section section, const std::string &subSection, const std::string &key, const std::string &value);
    void setValue(Section section, const std::string &key, const char * value);
    void setValue(Section section, const std::string &key, int value);
    void setValue(Section section, const std::string &key, double value);
    void setValue(Section section, const std::string &key, bool value);

    // Recent files list helper
    std::vector<std::string> getRecentFiles() const;
    void addRecentFile(const std::string &utf8Path, size_t maxEntries = 10);

    // Build synthesizer configuration from current settings
    SynthCoreConfig getSynthConfig() const;

    // QWERTY key (ASCII uppercase string like "Z", "S", "Q", "2") -> MIDI note number
    std::map<std::string, int> getMapping(int firstOctave) const;

    static std::string getConfigDir();
    void clear();

private:
    std::string getFullKey(Section section, const std::string &subSection, const std::string &key) const;
    std::string getStringUnlocked(Section section, const std::string &subSection, const std::string &key,
                                  const std::string &defaultValue) const;
    int getIntUnlocked(Section section, const std::string &subSection, const std::string &key, int defaultValue) const;
    double getDoubleUnlocked(Section section, const std::string &subSection, const std::string &key,
                             double defaultValue) const;
    void notifySettingChanged(Section section, const std::string &key, const std::string &rawValue);
    void dispatchNotifications(const std::vector<std::tuple<Section, std::string, std::string>> &items);
    bool loadUnlocked();
    bool saveUnlocked() const;

    static ConfManager * s_instance;
    std::string _iniFilePath;
    mutable std::recursive_mutex _mutex;
    std::map<std::string, std::string> _entries;
    std::vector<IConfListener *> _listeners;
    int _batchDepth = 0;
    std::vector<std::tuple<Section, std::string, std::string>> _pendingNotifications;
};

#endif // CONFMANAGER_H
