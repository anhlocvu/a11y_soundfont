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

#include "confmanager.h"
#include "coresettings.h"
#include "keynamemanager.h"
#include "utils.h"
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <climits>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <locale>
#include <memory>
#include <sstream>

namespace
{
std::mutex g_confSingletonMutex;
}

ConfManager * ConfManager::s_instance = nullptr;

ConfManager * ConfManager::getInstance()
{
    std::lock_guard<std::mutex> lock(g_confSingletonMutex);
    if (s_instance == nullptr)
    {
        s_instance = new ConfManager();
        CoreSettings::loadAllSamples = s_instance->getBool(SECTION_NONE, "load_all_samples", false);
        CoreSettings::modulatorVelToFilterType = []() {
            return getInstance()->getInt(SECTION_NONE, "mod_vel_to_filter_type", 1);
        };
        CoreSettings::sfzKeyNumber = [](const std::string &keyName) {
            return KeyNameManager::getInstance()->getKeyNum(keyName);
        };
        const int midC = s_instance->getInt(SECTION_DISPLAY, "name_middle_c", KeyNameManager::NAME_MIDDLE_C_60_C4);
        KeyNameManager::getInstance()->setMiddleC(static_cast<KeyNameManager::NameMiddleC>(
            std::clamp(midC, 0, 2)));
    }
    return s_instance;
}

void ConfManager::kill()
{
    std::lock_guard<std::mutex> lock(g_confSingletonMutex);
    delete s_instance;
    s_instance = nullptr;
}

ConfManager::ConfManager(std::string iniFilePath)
{
    if (iniFilePath.empty())
        _iniFilePath = Utils::pathToUtf8(Utils::pathFromUtf8(getConfigDir()) / "config.ini");
    else
        _iniFilePath = std::move(iniFilePath);

    loadUnlocked();
}

ConfManager::~ConfManager()
{
    saveUnlocked();
}

void ConfManager::addListener(IConfListener * listener)
{
    if (listener == nullptr)
        return;
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    if (std::find(_listeners.begin(), _listeners.end(), listener) == _listeners.end())
        _listeners.push_back(listener);
}

void ConfManager::removeListener(IConfListener * listener)
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    _listeners.erase(std::remove(_listeners.begin(), _listeners.end(), listener), _listeners.end());
}

bool ConfManager::setConfigFile(const std::string &iniFilePath)
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    _iniFilePath = iniFilePath;
    _entries.clear();
    return loadUnlocked();
}

std::string ConfManager::configFile() const
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    return _iniFilePath;
}

bool ConfManager::save() const
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    return saveUnlocked();
}

bool ConfManager::reload()
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    _entries.clear();
    return loadUnlocked();
}

void ConfManager::clear()
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    _entries.clear();
}

void ConfManager::beginBatch()
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    ++_batchDepth;
}

void ConfManager::endBatch()
{
    std::vector<std::tuple<Section, std::string, std::string>> toNotify;
    {
        std::lock_guard<std::recursive_mutex> lock(_mutex);
        if (_batchDepth > 0)
            --_batchDepth;
        if (_batchDepth == 0)
        {
            saveUnlocked();
            toNotify.swap(_pendingNotifications);
        }
    }
    if (!toNotify.empty())
        dispatchNotifications(toNotify);
}

std::string ConfManager::getString(Section section, const std::string &key, const std::string &defaultValue) const
{
    return getStringSub(section, "", key, defaultValue);
}

std::string ConfManager::getStringUnlocked(Section section, const std::string &subSection, const std::string &key,
                                           const std::string &defaultValue) const
{
    auto it = _entries.find(getFullKey(section, subSection, key));
    if (it == _entries.end())
        return defaultValue;
    return it->second;
}

std::string ConfManager::getStringSub(Section section, const std::string &subSection, const std::string &key,
                                      const std::string &defaultValue) const
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    return getStringUnlocked(section, subSection, key, defaultValue);
}

int ConfManager::getInt(Section section, const std::string &key, int defaultValue) const
{
    return getIntSub(section, "", key, defaultValue);
}

int ConfManager::getIntUnlocked(Section section, const std::string &subSection, const std::string &key, int defaultValue) const
{
    std::string raw = getStringUnlocked(section, subSection, key, "");
    if (raw.empty())
        return defaultValue;
    errno = 0;
    char * end = nullptr;
    long v = std::strtol(raw.c_str(), &end, 10);
    if (errno == ERANGE || end == raw.c_str() || *end != '\0' || v < INT_MIN || v > INT_MAX)
        return defaultValue;
    return static_cast<int>(v);
}

int ConfManager::getIntSub(Section section, const std::string &subSection, const std::string &key, int defaultValue) const
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    return getIntUnlocked(section, subSection, key, defaultValue);
}

double ConfManager::getDouble(Section section, const std::string &key, double defaultValue) const
{
    return getDoubleSub(section, "", key, defaultValue);
}

double ConfManager::getDoubleUnlocked(Section section, const std::string &subSection, const std::string &key,
                                      double defaultValue) const
{
    std::string raw = getStringUnlocked(section, subSection, key, "");
    if (raw.empty())
        return defaultValue;
    double v = defaultValue;
    auto res = std::from_chars(raw.data(), raw.data() + raw.size(), v);
    if (res.ec != std::errc{} || res.ptr != raw.data() + raw.size())
        return defaultValue;
    return v;
}

double ConfManager::getDoubleSub(Section section, const std::string &subSection, const std::string &key,
                                 double defaultValue) const
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    return getDoubleUnlocked(section, subSection, key, defaultValue);
}

bool ConfManager::getBool(Section section, const std::string &key, bool defaultValue) const
{
    return getBoolSub(section, "", key, defaultValue);
}

bool ConfManager::getBoolSub(Section section, const std::string &subSection, const std::string &key,
                             bool defaultValue) const
{
    std::string raw = Utils::toLowerAscii(Utils::trim(getStringSub(section, subSection, key, "")));
    if (raw.empty())
        return defaultValue;
    if (raw == "1" || raw == "true" || raw == "yes" || raw == "on")
        return true;
    if (raw == "0" || raw == "false" || raw == "no" || raw == "off")
        return false;
    return defaultValue;
}

void ConfManager::setValue(Section section, const std::string &key, const std::string &value)
{
    setValueSub(section, "", key, value);
}

void ConfManager::setValueSub(Section section, const std::string &subSection, const std::string &key,
                              const std::string &value)
{
    bool immediateNotify = false;
    {
        std::lock_guard<std::recursive_mutex> lock(_mutex);
        _entries[getFullKey(section, subSection, key)] = value;
        if (section == SECTION_NONE && key == "load_all_samples")
            CoreSettings::loadAllSamples = (value == "true" || value == "1");
        if (section == SECTION_DISPLAY && key == "name_middle_c")
        {
            const int midC = getIntUnlocked(SECTION_DISPLAY, "", "name_middle_c", KeyNameManager::NAME_MIDDLE_C_60_C4);
            KeyNameManager::getInstance()->setMiddleC(static_cast<KeyNameManager::NameMiddleC>(
                std::clamp(midC, 0, 2)));
        }
        if (_batchDepth > 0)
        {
            _pendingNotifications.emplace_back(section, key, value);
        }
        else
        {
            saveUnlocked();
            immediateNotify = true;
        }
    }
    if (immediateNotify)
        notifySettingChanged(section, key, value);
}

void ConfManager::setValue(Section section, const std::string &key, const char * value)
{
    setValueSub(section, "", key, std::string(value ? value : ""));
}

void ConfManager::setValue(Section section, const std::string &key, int value)
{
    setValueSub(section, "", key, std::to_string(value));
}

void ConfManager::setValue(Section section, const std::string &key, double value)
{
    std::ostringstream oss;
    oss.imbue(std::locale::classic());
    oss << value;
    setValueSub(section, "", key, oss.str());
}

void ConfManager::setValue(Section section, const std::string &key, bool value)
{
    setValueSub(section, "", key, std::string(value ? "true" : "false"));
}

std::vector<std::string> ConfManager::getRecentFiles() const
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    std::vector<std::string> files;
    for (int i = 0; i < 10; ++i)
    {
        std::string f = getStringUnlocked(SECTION_RECENT_FILES, "", "file_" + std::to_string(i), "");
        if (!f.empty())
            files.push_back(f);
    }
    return files;
}

void ConfManager::addRecentFile(const std::string &utf8Path, size_t maxEntries)
{
    if (utf8Path.empty())
        return;
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    std::vector<std::string> files;
    for (size_t i = 0; i < maxEntries; ++i)
    {
        std::string f = getStringUnlocked(SECTION_RECENT_FILES, "", "file_" + std::to_string(i), "");
        if (!f.empty())
            files.push_back(f);
    }
    files.erase(std::remove(files.begin(), files.end(), utf8Path), files.end());
    files.insert(files.begin(), utf8Path);
    if (files.size() > maxEntries)
        files.resize(maxEntries);

    for (size_t i = 0; i < maxEntries; ++i)
    {
        std::string key = getFullKey(SECTION_RECENT_FILES, "", "file_" + std::to_string(i));
        if (i < files.size())
            _entries[key] = files[i];
        else
            _entries.erase(key);
    }
    saveUnlocked();
}

SynthCoreConfig ConfManager::getSynthConfig() const
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    SynthCoreConfig cfg;
    cfg.revLevel = getIntUnlocked(SECTION_SOUND_ENGINE, "", "rev_level", 0);
    cfg.revSize = getIntUnlocked(SECTION_SOUND_ENGINE, "", "rev_size", 50);
    cfg.revWidth = getIntUnlocked(SECTION_SOUND_ENGINE, "", "rev_width", 50);
    cfg.revDamping = getIntUnlocked(SECTION_SOUND_ENGINE, "", "rev_damping", 50);

    cfg.choLevel = getIntUnlocked(SECTION_SOUND_ENGINE, "", "cho_level", 0);
    cfg.choDepth = getIntUnlocked(SECTION_SOUND_ENGINE, "", "cho_depth", 50);
    cfg.choFrequency = getIntUnlocked(SECTION_SOUND_ENGINE, "", "cho_frequency", 20);

    cfg.masterGain = getDoubleUnlocked(SECTION_SOUND_ENGINE, "", "gain", 0.0);
    cfg.referencePitch = getIntUnlocked(SECTION_SOUND_ENGINE, "", "reference_pitch", 4400);
    cfg.modulatorVelToFilterType = getIntUnlocked(SECTION_NONE, "", "mod_vel_to_filter_type", 1);
    cfg.cpuBudget = getIntUnlocked(SECTION_SOUND_ENGINE, "", "cpu_budget", DEFAULT_CPU_BUDGET);
    return cfg;
}

std::map<std::string, int> ConfManager::getMapping(int firstOctave) const
{
    static const char * kDefaultKeys[] = {
        "Z", "S", "X", "D", "C", "V", "G", "B", "H", "N", "J", "M",
        "Q", "2", "W", "3", "E", "R", "5", "T", "6", "Y", "7", "U",
        "I", "9", "O", "0", "P"
    };
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    const int baseNote = std::clamp((firstOctave + 1) * 12, 0, 108);
    std::map<std::string, int> mapping;
    for (int i = 0; i < static_cast<int>(sizeof(kDefaultKeys) / sizeof(kDefaultKeys[0])); ++i)
    {
        const int note = baseNote + i;
        if (note >= 0 && note <= 127)
        {
            std::string custom = getStringUnlocked(SECTION_KEYBOARD, "", "key_" + std::to_string(i), kDefaultKeys[i]);
            if (!custom.empty())
                mapping[custom] = note;
        }
    }
    return mapping;
}

std::string ConfManager::getConfigDir()
{
#ifdef _WIN32
    wchar_t * appDataRaw = nullptr;
    size_t len = 0;
    std::filesystem::path baseDir;
    if (_wdupenv_s(&appDataRaw, &len, L"APPDATA") == 0 && appDataRaw != nullptr)
    {
        std::unique_ptr<wchar_t, decltype(&std::free)> appData(appDataRaw, &std::free);
        baseDir = std::filesystem::path(appData.get()) / "a11y_soundfont";
    }
    else
    {
        baseDir = std::filesystem::temp_directory_path() / "a11y_soundfont";
    }
    return Utils::pathToUtf8(baseDir);
#else
    const char * home = std::getenv("HOME");
    std::filesystem::path baseDir = (home ? std::filesystem::path(home) : std::filesystem::temp_directory_path())
                                  / ".config" / "a11y_soundfont";
    return Utils::pathToUtf8(baseDir);
#endif
}

std::string ConfManager::getFullKey(Section section, const std::string &subSection, const std::string &key) const
{
    std::string firstPart;
    switch (section)
    {
    case SECTION_NONE:         firstPart = "general";      break;
    case SECTION_DISPLAY:      firstPart = "display";      break;
    case SECTION_AUDIO:        firstPart = "audio";        break;
    case SECTION_BULK_RENAME:  firstPart = "bulk_rename";  break;
    case SECTION_COLORS:       firstPart = "colors";       break;
    case SECTION_KEYBOARD:     firstPart = "keyboard";     break;
    case SECTION_MIDI:         firstPart = "midi";         break;
    case SECTION_RECENT_FILES: firstPart = "recent_files"; break;
    case SECTION_SOUND_ENGINE: firstPart = "synth";        break;
    case SECTION_TOOLS:        firstPart = "tools";        break;
    case SECTION_WARNINGS:     firstPart = "warnings";     break;
    }

    std::string full = firstPart;
    if (!subSection.empty())
        full += "." + subSection;
    full += "/" + key;
    return full;
}

void ConfManager::notifySettingChanged(Section section, const std::string &key, const std::string &rawValue)
{
    dispatchNotifications({{section, key, rawValue}});
}

void ConfManager::dispatchNotifications(const std::vector<std::tuple<Section, std::string, std::string>> &items)
{
    std::vector<IConfListener *> snapshot;
    {
        std::lock_guard<std::recursive_mutex> lock(_mutex);
        snapshot = _listeners;
    }

    bool synthChanged = false;
    bool audioServerChanged = false;
    bool audioInputChanged = false;
    bool keyMapChanged = false;
    bool octaveChanged = false;
    bool divSortChanged = false;
    bool ifaceChanged = false;
    bool hasStereo = false;
    bool stereoVal = false;

    for (const auto &item : items)
    {
        const Section section = std::get<0>(item);
        const std::string &key = std::get<1>(item);
        const std::string &rawValue = std::get<2>(item);
        switch (section)
        {
        case SECTION_NONE:
            if (key == "stereo_modification")
            {
                hasStereo = true;
                stereoVal = (rawValue == "true" || rawValue == "1");
            }
            break;
        case SECTION_SOUND_ENGINE:
            synthChanged = true;
            break;
        case SECTION_AUDIO:
            if (key == "input")
                audioInputChanged = true;
            else if (key != "stereo_playback")
            {
                synthChanged = true;
                audioServerChanged = true;
            }
            break;
        case SECTION_MIDI:
            audioServerChanged = true;
            break;
        case SECTION_KEYBOARD:
            keyMapChanged = true;
            if (key == "octave_offset")
                octaveChanged = true;
            break;
        case SECTION_DISPLAY:
            if (key == "division_sort")
                divSortChanged = true;
            else if (key == "name_middle_c")
                ifaceChanged = true;
            break;
        default:
            break;
        }
    }

    for (IConfListener * l : snapshot)
    {
        if (l == nullptr)
            continue;
        if (hasStereo)
            l->onStereoEditingChanged(stereoVal);
        if (synthChanged)
            l->onSoundEngineConfigurationChanged();
        if (audioInputChanged)
            l->onAudioInputConfigurationChanged();
        if (audioServerChanged)
            l->onAudioServerConfigurationChanged();
        if (keyMapChanged)
            l->onKeyMapChanged();
        if (octaveChanged)
            l->onKeyboardOctaveChanged();
        if (divSortChanged)
            l->onDivisionSortChanged();
        if (ifaceChanged)
            l->onInterfaceChanged();
    }
}

bool ConfManager::loadUnlocked()
{
    std::filesystem::path p = Utils::pathFromUtf8(_iniFilePath);
    std::ifstream in(p, std::ios::in);
    if (!in.is_open())
        return false;

    std::string currentSection = "general";
    std::string line;
    while (std::getline(in, line))
    {
        std::string trimmed = Utils::trim(line);
        if (trimmed.empty() || trimmed[0] == ';' || trimmed[0] == '#')
            continue;
        if (trimmed.front() == '[' && trimmed.back() == ']')
        {
            currentSection = Utils::trim(trimmed.substr(1, trimmed.size() - 2));
            continue;
        }
        size_t eq = trimmed.find('=');
        if (eq == std::string::npos)
            continue;
        std::string k = Utils::trim(trimmed.substr(0, eq));
        std::string v = Utils::trim(trimmed.substr(eq + 1));
        if (!k.empty())
            _entries[currentSection + "/" + k] = v;
    }
    return true;
}

bool ConfManager::saveUnlocked() const
{
    if (_iniFilePath.empty())
        return false;
    std::filesystem::path p = Utils::pathFromUtf8(_iniFilePath);
    std::error_code ec;
    if (p.has_parent_path())
        std::filesystem::create_directories(p.parent_path(), ec);

    std::ofstream out(p, std::ios::out | std::ios::trunc);
    if (!out.is_open())
        return false;

    std::map<std::string, std::vector<std::pair<std::string, std::string>>> grouped;
    for (const auto &kv : _entries)
    {
        size_t slash = kv.first.find('/');
        std::string sec = (slash == std::string::npos) ? "general" : kv.first.substr(0, slash);
        std::string key = (slash == std::string::npos) ? kv.first : kv.first.substr(slash + 1);
        grouped[sec].emplace_back(key, kv.second);
    }

    for (const auto &secPair : grouped)
    {
        out << "[" << secPair.first << "]\n";
        for (const auto &item : secPair.second)
            out << item.first << "=" << item.second << "\n";
        out << "\n";
    }
    return out.good();
}
