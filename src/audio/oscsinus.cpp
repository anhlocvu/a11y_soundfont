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

#include "oscsinus.h"
#include <cmath>

namespace
{
constexpr double kTwoPi = 6.28318530717958647692;
}

OscSinus::OscSinus(uint32_t sampleRate) :
    _sampleRate(sampleRate > 0 ? sampleRate : 48000),
    _freq(440.0),
    _currentPhase(0.0),
    _deltaPhase(0.0)
{
    computeDeltaPhase();
}

void OscSinus::setSampleRate(uint32_t sampleRate)
{
    if (sampleRate > 0)
    {
        _sampleRate = sampleRate;
        computeDeltaPhase();
    }
}

void OscSinus::setFreq(double freq)
{
    _freq = (freq > 0.0) ? freq : 0.0;
    computeDeltaPhase();
}

void OscSinus::computeDeltaPhase()
{
    _deltaPhase = kTwoPi * _freq / static_cast<double>(_sampleRate);
}

void OscSinus::addData(float * dataL, float * dataR, uint32_t len, float gain)
{
    if (gain <= 0.0f || _freq <= 0.0)
        return;

    for (uint32_t i = 0; i < len; ++i)
    {
        const float sample = gain * static_cast<float>(std::sin(_currentPhase));
        if (dataL != nullptr)
            dataL[i] += sample;
        if (dataR != nullptr)
            dataR[i] += sample;
        _currentPhase += _deltaPhase;
        if (_currentPhase >= kTwoPi)
            _currentPhase -= kTwoPi;
    }
}
