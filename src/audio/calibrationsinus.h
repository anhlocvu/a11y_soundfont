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

#ifndef CALIBRATIONSINUS_H
#define CALIBRATIONSINUS_H

#include "oscsinus.h"
#include <atomic>
#include <cstdint>

/// Reference pitch sine generator (on/off with smooth 20ms ramp).
class CalibrationSinus
{
public:
    explicit CalibrationSinus(uint32_t sampleRate = 48000);

    void setSampleRate(uint32_t sampleRate);
    void setPitch(int key, double referenceHz = 440.0);
    void on();
    void off();
    bool isActive() const { return _isActive.load(); }

    void addData(float * dataL, float * dataR, uint32_t len);

private:
    OscSinus _sinus;
    uint32_t _sampleRate;
    std::atomic<bool> _isActive;
    double _level;
};

#endif // CALIBRATIONSINUS_H
