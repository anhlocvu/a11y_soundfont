/***************************************************************************
**                                                                        **
**  Polyphone, a soundfont editor                                         **
**  Copyright (C) 2013-2024 Davy Triponney                                **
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
****************************************************************************
**           Author: Davy Triponney                                       **
**  Website/Contact: https://www.polyphone.io                             **
**             Date: 01.01.2013                                           **
***************************************************************************/

#include "attribute.h"
#include <algorithm>

const std::vector<AttributeType> Attribute::s_attributesForPrstMod = {
    champ_fineTune, champ_coarseTune, champ_scaleTuning,
    champ_initialAttenuation, champ_initialFilterFc, champ_initialFilterQ,
    champ_pan, champ_chorusEffectsSend, champ_reverbEffectsSend,
    champ_delayVolEnv, champ_attackVolEnv, champ_holdVolEnv, champ_decayVolEnv, champ_sustainVolEnv, champ_releaseVolEnv,
    champ_keynumToVolEnvHold, champ_keynumToVolEnvDecay,
    champ_delayModEnv, champ_attackModEnv, champ_holdModEnv, champ_decayModEnv, champ_sustainModEnv, champ_releaseModEnv,
    champ_keynumToModEnvHold, champ_keynumToModEnvDecay,
    champ_modEnvToPitch, champ_modEnvToFilterFc,
    champ_delayModLFO, champ_freqModLFO,
    champ_modLfoToPitch, champ_modLfoToVolume, champ_modLfoToFilterFc,
    champ_delayVibLFO, champ_freqVibLFO,
    champ_vibLfoToPitch
};

const std::vector<AttributeType> Attribute::s_attributesForInstMod = {
    champ_overridingRootKey,
    champ_fineTune, champ_coarseTune, champ_scaleTuning,
    champ_initialAttenuation, champ_initialFilterFc, champ_initialFilterQ,
    champ_pan, champ_chorusEffectsSend, champ_reverbEffectsSend,
    champ_delayVolEnv, champ_attackVolEnv, champ_holdVolEnv, champ_decayVolEnv, champ_sustainVolEnv, champ_releaseVolEnv,
    champ_keynumToVolEnvHold, champ_keynumToVolEnvDecay,
    champ_delayModEnv, champ_attackModEnv, champ_holdModEnv, champ_decayModEnv, champ_sustainModEnv, champ_releaseModEnv,
    champ_keynumToModEnvHold, champ_keynumToModEnvDecay,
    champ_modEnvToPitch, champ_modEnvToFilterFc,
    champ_delayModLFO, champ_freqModLFO,
    champ_modLfoToPitch, champ_modLfoToVolume, champ_modLfoToFilterFc,
    champ_delayVibLFO, champ_freqVibLFO,
    champ_vibLfoToPitch,
    champ_exclusiveClass, champ_sampleModes,
    champ_startAddrsOffset, champ_startAddrsCoarseOffset, champ_endAddrsOffset, champ_endAddrsCoarseOffset,
    champ_startloopAddrsOffset, champ_startloopAddrsCoarseOffset, champ_endloopAddrsOffset, champ_endloopAddrsCoarseOffset
};

std::string Attribute::getDescription(AttributeType champ, bool isPrst)
{
    switch (champ)
    {
    case champ_startAddrsOffset: return "Sample start offset";
    case champ_startAddrsCoarseOffset: return "Sample start offset (x 32768)";
    case champ_endAddrsOffset: return "Sample end offset";
    case champ_endAddrsCoarseOffset: return "Sample end offset (x 32768)";
    case champ_startloopAddrsOffset: return "Loop start offset";
    case champ_startloopAddrsCoarseOffset: return "Loop start offset (x 32768)";
    case champ_endloopAddrsOffset: return "Loop end offset";
    case champ_endloopAddrsCoarseOffset: return "Loop end offset (x 32768)";
    case champ_modLfoToPitch: return "Mod LFO to pitch (cents)";
    case champ_vibLfoToPitch: return "Vib LFO to pitch (cents)";
    case champ_modEnvToPitch: return "Mod env to pitch (cents)";
    case champ_initialFilterFc: return isPrst ? "Filter cutoff (multiplier)" : "Filter cutoff (Hz)";
    case champ_initialFilterQ: return "Filter resonance (dB)";
    case champ_modLfoToFilterFc: return "Mod LFO to filter (cents)";
    case champ_modEnvToFilterFc: return "Mod env to filter (cents)";
    case champ_modLfoToVolume: return "Mod LFO to volume (dB)";
    case champ_chorusEffectsSend: return "Chorus (%)";
    case champ_reverbEffectsSend: return "Reverb (%)";
    case champ_pan: return isPrst ? "Pan [-100;100]" : "Pan [-50;50]";
    case champ_delayModLFO: return isPrst ? "Mod LFO delay (multiplier)" : "Mod LFO delay (s)";
    case champ_freqModLFO: return isPrst ? "Mod LFO freq (multiplier)" : "Mod LFO freq (Hz)";
    case champ_delayVibLFO: return isPrst ? "Vib LFO delay (multiplier)" : "Vib LFO delay (s)";
    case champ_freqVibLFO: return isPrst ? "Vib LFO freq (multiplier)" : "Vib LFO freq (Hz)";
    case champ_delayModEnv: return isPrst ? "Mod env delay (multiplier)" : "Mod env delay (s)";
    case champ_attackModEnv: return isPrst ? "Mod env attack (multiplier)" : "Mod env attack (s)";
    case champ_holdModEnv: return isPrst ? "Mod env hold (multiplier)" : "Mod env hold (s)";
    case champ_decayModEnv: return isPrst ? "Mod env decay (multiplier)" : "Mod env decay (s)";
    case champ_sustainModEnv: return "Mod env sustain (%)";
    case champ_releaseModEnv: return isPrst ? "Mod env release (multiplier)" : "Mod env release (s)";
    case champ_keynumToModEnvHold: return "Key to Mod env hold (cents)";
    case champ_keynumToModEnvDecay: return "Key to Mod env decay (cents)";
    case champ_delayVolEnv: return isPrst ? "Vol env delay (multiplier)" : "Vol env delay (s)";
    case champ_attackVolEnv: return isPrst ? "Vol env attack (multiplier)" : "Vol env attack (s)";
    case champ_holdVolEnv: return isPrst ? "Vol env hold (multiplier)" : "Vol env hold (s)";
    case champ_decayVolEnv: return isPrst ? "Vol env decay (multiplier)" : "Vol env decay (s)";
    case champ_sustainVolEnv: return "Vol env sustain (dB)";
    case champ_releaseVolEnv: return isPrst ? "Vol env release (multiplier)" : "Vol env release (s)";
    case champ_keynumToVolEnvHold: return "Key to Vol env hold (cents)";
    case champ_keynumToVolEnvDecay: return "Key to Vol env decay (cents)";
    case champ_keyRange: return "Key range";
    case champ_velRange: return "Velocity range";
    case champ_keynum: return "Fixed key";
    case champ_velocity: return "Fixed velocity";
    case champ_initialAttenuation: return "Attenuation (dB)";
    case champ_coarseTune: return "Tuning (semitones)";
    case champ_fineTune: return "Tuning (cents)";
    case champ_sampleModes: return "Loop playback";
    case champ_scaleTuning: return "Scale tuning";
    case champ_exclusiveClass: return "Exclusive class";
    case champ_overridingRootKey: return "Root key";
    case champ_byOriginalPitch: return "Sample root key";
    case champ_dwLength: return "Sample length";
    case champ_dwStartLoop: return "Loop start";
    case champ_dwEndLoop: return "Loop end";
    case champ_chPitchCorrection: return "Pitch correction (cents)";
    default: return "Unknown";
    }
}

const std::vector<AttributeType> &Attribute::getAttributeListForMod(bool isPrst)
{
    return isPrst ? s_attributesForPrstMod : s_attributesForInstMod;
}

bool Attribute::isValidAttributeForMod(AttributeType attribute, bool isPrst)
{
    const auto &list = isPrst ? s_attributesForPrstMod : s_attributesForInstMod;
    return std::find(list.begin(), list.end(), attribute) != list.end();
}
