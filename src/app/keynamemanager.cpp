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

#include "keynamemanager.h"
#include "utils.h"
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <mutex>

namespace
{
std::mutex g_keyNameSingletonMutex;
}

KeyNameManager * KeyNameManager::s_instance = nullptr;

KeyNameManager::KeyNameManager(NameMiddleC middleC) :
    _nameMiddleC(middleC)
{
}

KeyNameManager * KeyNameManager::getInstance()
{
    std::lock_guard<std::mutex> lock(g_keyNameSingletonMutex);
    if (s_instance == nullptr)
        s_instance = new KeyNameManager(NAME_MIDDLE_C_60_C4);
    return s_instance;
}

void KeyNameManager::kill()
{
    std::lock_guard<std::mutex> lock(g_keyNameSingletonMutex);
    delete s_instance;
    s_instance = nullptr;
}

void KeyNameManager::setMiddleC(NameMiddleC middleC)
{
    _nameMiddleC.store(middleC, std::memory_order_relaxed);
}

std::string KeyNameManager::getKeyName(unsigned int keyNum, bool forceTextWithSharp,
                                       bool avoidSharp, bool forceNumeric,
                                       bool asciiAccidentals) const
{
    if (forceNumeric && !forceTextWithSharp)
        return std::to_string(keyNum);

    static const char * kSharpNamesAscii[12] = {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };
    static const char * kFlatNamesAscii[12] = {
        "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"
    };

    const NameMiddleC mid = _nameMiddleC.load(std::memory_order_relaxed);
    const int octaveOffset = (mid == NAME_MIDDLE_C_60_C3) ? -2
                           : (mid == NAME_MIDDLE_C_60_C5) ? 0
                           : -1; // C4 = 60 -> (60 / 12) + (-1) = 4

    const int octave = static_cast<int>(keyNum / 12) + octaveOffset;
    const unsigned int semitone = keyNum % 12;

    std::string noteName = avoidSharp ? kFlatNamesAscii[semitone] : kSharpNamesAscii[semitone];
    if (!asciiAccidentals && noteName.size() == 2)
    {
        if (noteName[1] == '#')
            noteName = std::string(1, noteName[0]) + "\xE2\x99\xAF";
        else if (noteName[1] == 'b')
            noteName = std::string(1, noteName[0]) + "\xE2\x99\xAD";
    }

    return noteName + std::to_string(octave);
}

int KeyNameManager::getKeyNum(std::string keyName, bool tryHard) const
{
    keyName = Utils::trim(keyName);
    if (keyName.empty())
        return -1;

    // Normalize Unicode sharp/flat symbols to ASCII
    auto replaceAll = [](std::string &s, const std::string &from, const std::string &to) {
        size_t pos = 0;
        while ((pos = s.find(from, pos)) != std::string::npos)
        {
            s.replace(pos, from.size(), to);
            pos += to.size();
        }
    };
    replaceAll(keyName, "\xE2\x99\xAF", "#");
    replaceAll(keyName, "\xE2\x99\xAD", "b");

    // Check plain integer MIDI note number first
    bool allDigits = !keyName.empty();
    for (char ch : keyName)
    {
        if (!std::isdigit(static_cast<unsigned char>(ch)))
        {
            allDigits = false;
            break;
        }
    }
    if (allDigits)
    {
        int val = std::atoi(keyName.c_str());
        return (val >= 0 && val <= 127) ? val : -1;
    }

    char letter = static_cast<char>(std::toupper(static_cast<unsigned char>(keyName[0])));
    int semitone = -1;
    switch (letter)
    {
    case 'C': semitone = 0; break;
    case 'D': semitone = 2; break;
    case 'E': semitone = 4; break;
    case 'F': semitone = 5; break;
    case 'G': semitone = 7; break;
    case 'A': semitone = 9; break;
    case 'B': semitone = 11; break;
    default: return -1;
    }

    size_t idx = 1;
    if (idx < keyName.size())
    {
        if (keyName[idx] == '#')
        {
            semitone += 1;
            ++idx;
        }
        else if (keyName[idx] == 'b' || keyName[idx] == 'B')
        {
            semitone -= 1;
            ++idx;
        }
    }

    std::string octStr = keyName.substr(idx);
    if (octStr.empty())
        return -1;

    // Reject garbage trailing text unless tryHard is true
    errno = 0;
    char * endPtr = nullptr;
    long octave = std::strtol(octStr.c_str(), &endPtr, 10);
    if (errno == ERANGE || endPtr == octStr.c_str() || (!tryHard && *endPtr != '\0') ||
        octave < -10 || octave > 20)
        return -1;

    const NameMiddleC mid = _nameMiddleC.load(std::memory_order_relaxed);
    const int octaveOffset = (mid == NAME_MIDDLE_C_60_C3) ? -2
                           : (mid == NAME_MIDDLE_C_60_C5) ? 0
                           : -1;
    const long midi = (octave - octaveOffset) * 12 + semitone;
    return (midi >= 0 && midi <= 127) ? static_cast<int>(midi) : -1;
}
