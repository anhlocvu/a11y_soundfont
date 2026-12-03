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

#ifndef KEYNAMEMANAGER_H
#define KEYNAMEMANAGER_H

#include <atomic>
#include <string>

/// Converts between MIDI key numbers (0..127) and human/screen-reader-friendly note names.
class KeyNameManager
{
public:
    enum NameMiddleC
    {
        NAME_MIDDLE_C_60_C3 = 0, // Yamaha style: C3 = MIDI 60
        NAME_MIDDLE_C_60_C4 = 1, // Scientific pitch: C4 = MIDI 60 (default)
        NAME_MIDDLE_C_60_C5 = 2  // FL Studio style: C5 = MIDI 60
    };

    explicit KeyNameManager(NameMiddleC middleC = NAME_MIDDLE_C_60_C4);

    static KeyNameManager * getInstance();
    static void kill();

    void setMiddleC(NameMiddleC middleC);
    NameMiddleC middleC() const { return _nameMiddleC.load(std::memory_order_relaxed); }

    /// Format MIDI note 0..127 as a note name (ASCII '#'/'b' by default for reliable NVDA pronunciation).
    std::string getKeyName(unsigned int keyNum, bool forceTextWithSharp = false,
                           bool avoidSharp = false, bool forceNumeric = false,
                           bool asciiAccidentals = true) const;

    /// Parse a note name (e.g. "C4", "F#3", "Bb2", "60") into MIDI note number 0..127, or -1 if invalid.
    int getKeyNum(std::string keyName, bool tryHard = false) const;

private:
    static KeyNameManager * s_instance;
    std::atomic<NameMiddleC> _nameMiddleC;
};

#endif // KEYNAMEMANAGER_H
