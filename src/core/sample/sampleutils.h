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

#ifndef SAMPLEUTILS_H
#define SAMPLEUTILS_H

#include "basetypes.h"
#include <complex>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// Fast Fourier transform (radix 2, double precision), the twiddle factors being computed once for the repeated
// transforms of a same size
class FourierTransform
{
public:
    explicit FourierTransform(int size); // Power of 2
    int getSize() const { return _size; }

    // In-place transform of getSize() values, the inverse transform being divided by the size
    void transform(std::vector<std::complex<double> > &data, bool inverse) const;

private:
    int _size;
    std::vector<std::complex<double> > _twiddles; // exp(-2 i pi k / size) for k < size / 2
};

class SampleUtils
{
public:
    enum NoiseReference
    {
        NOISE_UNKNOWN,
        NOISE_BEFORE_ONSET,
        NOISE_AT_END
    };

    static std::vector<float> int24ToFloat(const int16_t * data16, const uint8_t * data24, uint32_t length);
    static void floatToInt24(const std::vector<float> &data, int16_t *& data16, uint8_t *& data24);
    static std::vector<float> resampleMono(const std::vector<float> &vData, double echInit, double echFinal);
    static void fillSincTable(float * table, int order, int subdivisions, double kaiserBesserBeta);
    // Low pass and / or high pass filter (frequency <= 0 if not used), Butterworth of the given order or brick wall if -1
    static std::vector<float> bandFilter(const std::vector<float> &vData, double dwSmplRate, double lowPassFrequency,
                                         double highPassFrequency, int order);
    static std::vector<float> getFourierTransform(const std::vector<float> &input);

    // These functions modify vData and return it: call them with std::move(vData) when the result replaces it, so that
    // the data is not copied
    static std::vector<float> normalize(std::vector<float> vData, float dVal, float &db);
    static std::vector<float> multiply(std::vector<float> vData, float dMult, float &db);
    static std::vector<float> loopStep2(std::vector<float> vData, uint32_t loopStart, uint32_t loopEnd, uint32_t loopCrossfadeLength, bool withTrimEnd);
    static std::vector<float> trimStart(std::vector<float> vData, uint32_t pos); // Unchanged if less than 8 values would remain

    // Add other multiplied by gain to data (on the length of the shortest)
    static void add(std::vector<float> &data, const std::vector<float> &other, double gain);

    // Length values read from the beginning of the data, repeating the loop if any (otherwise completed with zeros)
    static std::vector<float> readWithLoop(const std::vector<float> &vData, uint32_t loopStart, uint32_t loopEnd, uint32_t length);

    // Same rule as the analysis (SoundAnalyzer): loop of at least 3 values inside the data
    static bool isLooped(uint32_t loopStart, uint32_t loopEnd, uint32_t length);

    // Start of the sound: first value above -50 dB relative to the peak, or 10 dB above the peaks of the noise when the
    // noise floor can be measured (before the sound, otherwise at the end of a sound that is not looped). 0 if not found
    // noiseFloorDb: RMS level of the noise in dBFS, -200 if unknown
    static uint32_t findOnset(const std::vector<float> &vData, uint32_t dwSmplRate, bool looped, double &noiseFloorDb,
                              NoiseReference * noiseReference = nullptr);

    // Position for removing the beginning of a sample: its onset moved back to the zero crossing before (10 ms maximum), so
    // that the remaining data does not start with a jump
    static uint32_t findTrimStart(const std::vector<float> &vData, uint32_t dwSmplRate, bool looped);

    // Same with a threshold in dBFS, NaN for the automatic detection above: the onset is then the first value whose
    // absolute value reaches the threshold (0 if none)
    static uint32_t findTrimStart(const std::vector<float> &vData, uint32_t dwSmplRate, bool looped, double thresholdDb);

    // Level in dBFS below which the end of a sound is blank: 6 dB above the peaks of the background noise measured at the
    // end of the sound (or before the sound if the end is still sounding), -90 dB at least or if no noise can be measured
    static double findBlankThresholdAtEnd(const std::vector<float> &vData, uint32_t dwSmplRate);

    // Blank at the end of a sound, after lastPosition, the last value whose absolute value reaches the threshold (dBFS).
    // fadeLength: length of the fade-out prolonging the decay of the sound after this position (40 dB at the speed of
    // the last 20 dB before the threshold, between 20 ms and 1 s). Return false if no value reaches the threshold
    static bool findTrimEnd(const std::vector<float> &vData, uint32_t dwSmplRate, double thresholdDb, uint32_t &lastPosition,
                            uint32_t &fadeLength);

    // Fade-out on the values [start, start + length[ (those that exist), the gain decreasing like a natural decay down
    // to 0 at the last position
    static void fadeOut(std::vector<float> &vData, uint32_t start, uint32_t length);

    // Steady part of a sound (found by a segmentation of its envelope in straight lines), return false if there is
    // none (decaying or percussive sound): the positions are then the most stable part after the attack
    static bool findSteadyPart(const std::vector<float> &fData, uint32_t dwSmplRate, uint32_t &posStart, uint32_t &posEnd);
    static bool loopStep1(const std::vector<float> &vData, uint32_t dwSmplRate, uint32_t &loopStart, uint32_t &loopEnd, uint32_t &loopCrossfadeLength);
    static std::vector<uint32_t> findMax(const std::vector<float> &vectData, int maxNb, float minFrac = 0);
    static int lastLettersToRemove(std::string str1, std::string str2);

    // Quick and rough estimation of the error at a loop point, comparing the waveforms on a few values before (and after
    // if bipolar) the loop points. Blind to the level or timbre changes left by a crossfade: see SoundAnalyzer::getLoop
    // for a full analysis.
    // - if the result is < 0.05 it can be considered as OK
    // - if > 0.150 => you will probably hear the loop point
    // if maxValue is -1, the algorithm will compute it
    // if checknumber is high, the accuracy is best but it needs more samples to compute
    static float quickLoopError(const std::vector<float> &vData, uint32_t loopStart, uint32_t loopEnd, uint32_t checkNumber, bool bipolar, float maxValue = -1);

    // Levels
    static float peak(const float * data, uint32_t length); // Maximum absolute value
    static void limitToFullScale(std::vector<float> &vData); // Attenuation if the peak is above 1
    static float rms(const float * data, uint32_t length);
    // Cumulative sums of the squares (size + 1 values): the RMS of any part is then computed in constant time
    static std::vector<double> cumulativeSquares(const std::vector<float> &vData);
    static double rms(const std::vector<double> &cumulativeSquares, int start, int end); // end excluded
    static std::vector<double> rmsEnvelope(const std::vector<double> &cumulativeSquares, int window, int hop, int start = 0, int end = -1);
    static double toDb(double amplitude, double floor = -200);

    // Pitch: key 69 = A4 = 440 Hz
    static double keyToFrequency(double key);
    static double frequencyToKey(double frequency);
    // Closest key of a fractional key, with the pitch correction in cents compensating the difference (as the correction
    // of a sample: a sound a little sharp needs a negative correction)
    static void toKeyAndCorrection(double key, int &closestKey, int &correction);

    // Statistics
    static double percentile(std::vector<double> values, double fraction); // Interpolated
    static double median(const std::vector<double> &values);
    // Weighted least squares y = slope * x + intercept (not weighted if w is empty), return false if not enough points
    static bool linearRegression(const std::vector<double> &x, const std::vector<double> &y, const std::vector<double> &w,
                                 double &slope, double &intercept);

    static int nextPowerOfTwo(int n); // Power of 2 greater than or equal to n (at least 1)
    static std::string deriveStereoBaseName(const std::string &leftName, const std::string &rightName);

    static std::vector<uint8_t> compressSample(int16_t* data16, uint32_t sampleLength, uint32_t sampleRate, double oggQuality);

private:
    // Values completed with zeros up to a power of 2
    static std::vector<std::complex<double> > toComplex(const std::vector<float> &fData);
    // Real part of the first values, attenuated if the peak is above 1
    static std::vector<float> toReal(const std::vector<std::complex<double> > &cpxData, int size);
    // Signal transformed in the frequency domain, each component multiplied by gain(frequency, module, maximum module of
    // the spectrum), and transformed back
    static std::vector<float> filterSpectrum(const std::vector<float> &vData, double sampleRate,
                                             const std::function<double(double, double, double)> &gain);
    static std::vector<uint32_t> loopErrorOffsets(uint32_t checkNumber);
    static float loopError(const float * data, uint32_t length, uint32_t loopStart, uint32_t loopEnd,
                           const std::vector<uint32_t> &offsets, bool bipolar, float maxValue);
};

#endif // SAMPLEUTILS_H
