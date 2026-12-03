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

#ifndef OSCSINUS_H
#define OSCSINUS_H

#include <cstdint>

/// Smooth phase-continuous sine wave oscillator for calibration tone generation.
class OscSinus
{
public:
    explicit OscSinus(uint32_t sampleRate = 48000);

    void setSampleRate(uint32_t sampleRate);
    void setFreq(double freq);
    void addData(float * dataL, float * dataR, uint32_t len, float gain);

private:
    void computeDeltaPhase();

    uint32_t _sampleRate;
    double _freq;
    double _currentPhase;
    double _deltaPhase;
};

#endif // OSCSINUS_H
