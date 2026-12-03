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

#include "enginevoiceparameters.h"
#include <algorithm>
#include <cmath>

SynthCoreConfig EngineVoiceParameters::clampConfig(const SynthCoreConfig &input)
{
    SynthCoreConfig out = input;
    out.choLevel = std::clamp(out.choLevel, 0, 100);
    out.choDepth = std::clamp(out.choDepth, 0, 100);
    out.choFrequency = std::clamp(out.choFrequency, 0, 100);
    out.revLevel = std::clamp(out.revLevel, 0, 100);
    out.revSize = std::clamp(out.revSize, 0, 100);
    out.revWidth = std::clamp(out.revWidth, 0, 100);
    out.revDamping = std::clamp(out.revDamping, 0, 100);
    out.masterGain = std::clamp(out.masterGain, -60.0, 24.0);
    out.referencePitch = std::clamp(out.referencePitch, 2000, 8000);
    out.cpuBudget = std::clamp(out.cpuBudget, 10, 100);
    return out;
}

void EngineVoiceParameters::applyPresetTuning(SynthCoreConfig &config, double referenceHz)
{
    const int tenths = static_cast<int>(std::llround(std::clamp(referenceHz, 200.0, 800.0) * 10.0));
    config.referencePitch = tenths;
}
