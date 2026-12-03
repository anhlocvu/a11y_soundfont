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

#include "calibrationsinus.h"
#include <algorithm>
#include <cmath>

CalibrationSinus::CalibrationSinus(uint32_t sampleRate) :
    _sinus(sampleRate),
    _sampleRate(sampleRate > 0 ? sampleRate : 48000),
    _isActive(false),
    _level(0.0)
{
    _sinus.setFreq(440.0);
}

void CalibrationSinus::setSampleRate(uint32_t sampleRate)
{
    if (sampleRate > 0)
    {
        _sampleRate = sampleRate;
        _sinus.setSampleRate(sampleRate);
    }
}

void CalibrationSinus::setPitch(int key, double referenceHz)
{
    if (referenceHz <= 0.0)
        referenceHz = 440.0;
    const double freq = referenceHz * std::pow(2.0, (key - 69) / 12.0);
    _sinus.setFreq(freq);
}

void CalibrationSinus::on()
{
    _isActive.store(true);
}

void CalibrationSinus::off()
{
    _isActive.store(false);
}

void CalibrationSinus::addData(float * dataL, float * dataR, uint32_t len)
{
    const bool active = _isActive.load();
    if (!active && _level <= 0.0)
        return;

    const double step = static_cast<double>(len) / (0.02 * static_cast<double>(_sampleRate));
    if (active)
        _level = std::min(1.0, _level + step);
    else
        _level = std::max(0.0, _level - step);

    if (_level > 0.0)
        _sinus.addData(dataL, dataR, len, static_cast<float>(0.25 * _level));
}
