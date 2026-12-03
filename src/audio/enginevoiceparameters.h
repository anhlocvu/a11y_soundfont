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

#ifndef ENGINEVOICEPARAMETERS_H
#define ENGINEVOICEPARAMETERS_H

#include "synthcoreconfig.h"

/// Holds and validates runtime synthesizer voice/effect parameters and format presets.
class EngineVoiceParameters
{
public:
    EngineVoiceParameters() = default;

    static SynthCoreConfig clampConfig(const SynthCoreConfig &input);
    static void applyPresetTuning(SynthCoreConfig &config, double referenceHz);
};

#endif // ENGINEVOICEPARAMETERS_H
