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

#include "soundanalyzer.h"
#include "utils.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <complex>
#include <cmath>
#include <algorithm>

// References for the algorithms:
// - pitch: YIN (de Cheveigné & Kawahara 2002), difference function computed with FFTs
// - harmonics: quadratic interpolation of the peaks on a Blackman-Harris spectrum, harmonic search and inharmonicity
//   fit (f_h / h)^2 = f0^2 (1 + B h^2) as in sms-tools
// - attack: end of the fast rise of the envelope (the "weakest effort" method of the Timbre Toolbox, Peeters et al.
//   2011, stops at the maximum and is misled by a later swell or a tremolo)
// - loudness: ITU-R BS.1770 K-weighting with the coefficients of libebur128 (valid for all sample rates)
// - loop: seam correlation, LPC residual at the junction (click detection), level / spectrum / pitch matches,
//   phase commensurability of the harmonics

namespace
{
typedef std::complex<double> Complex;

const double PI = 3.14159265358979323846;

int previousPowerOfTwo(int n)
{
    int result = 1;
    while (result * 2 <= n)
        result <<= 1;
    return result;
}

double roundDecimals(double value, int decimals)
{
    if (!std::isfinite(value))
        return 0;
    double factor = std::pow(10.0, decimals);
    return std::round(value * factor) / factor;
}

// Vertex of the parabola going through (-1, a), (0, b) and (1, c): offset of the position (between -1 and 1 for a local
// maximum) and value at this position
double parabolicPeak(double a, double b, double c, double &value)
{
    double denominator = a - 2 * b + c;
    double p = std::fabs(denominator) > 1e-12 ? 0.5 * (a - c) / denominator : 0;
    value = b - 0.25 * (a - c) * p;
    return p;
}

// A-weighting gain (linear amplitude) at a frequency
double aWeighting(double f)
{
    double f2 = f * f;
    double ra = 12194.0 * 12194.0 * f2 * f2 /
                ((f2 + 20.6 * 20.6) * std::sqrt((f2 + 107.7 * 107.7) * (f2 + 737.9 * 737.9)) * (f2 + 12194.0 * 12194.0));
    return ra * 1.2589254; // +2 dB
}

// Amplitude of the component at a frequency (DFT of a non uniformly sampled track)
double componentAmplitude(const std::vector<double> &times, const std::vector<double> &values, double frequency)
{
    double re = 0, im = 0;
    for (int i = 0; i < times.size(); i++)
    {
        re += values[i] * std::cos(2 * PI * frequency * times[i]);
        im -= values[i] * std::sin(2 * PI * frequency * times[i]);
    }
    return 2 * std::sqrt(re * re + im * im) / times.size();
}

// Find a periodic modulation (vibrato, tremolo) in a track: rate and amplitude, false if none
bool findModulation(std::vector<double> times, std::vector<double> values, double minRate, double maxRate,
                    double &rate, double &amplitude)
{
    if (times.size() < 16 || times.back() - times.front() < 2.5 / minRate)
        return false;

    // Remove the trend
    double slope, intercept;
    if (SampleUtils::linearRegression(times, values, std::vector<double>(), slope, intercept))
        for (int i = 0; i < values.size(); i++)
            values[i] -= slope * times[i] + intercept;

    std::vector<double> amplitudes;
    double bestAmplitude = 0, bestRate = 0;
    for (double f = 0.5 * minRate; f <= 1.5 * maxRate; f += 0.05)
    {
        double a = componentAmplitude(times, values, f);
        amplitudes.push_back(a);
        if (f >= minRate && f <= maxRate && a > bestAmplitude)
        {
            bestAmplitude = a;
            bestRate = f;
        }
    }

    // The peak must stand out
    if (bestAmplitude <= 0 || bestAmplitude < 2.5 * SampleUtils::median(amplitudes))
        return false;
    rate = bestRate;
    amplitude = bestAmplitude;
    return true;
}
}

SoundAnalyzer::SoundAnalyzer(const std::vector<float> &data, uint32_t sampleRate, uint32_t loopStart, uint32_t loopEnd,
                             double expectedFrequency) :
    _sampleRate(sampleRate == 0 ? 44100 : sampleRate),
    _length(static_cast<int>(data.size())),
    _loopStart(static_cast<int>(loopStart)),
    _loopEnd(static_cast<int>(loopEnd)),
    _expectedFrequency(expectedFrequency),
    _maxPitchFrames(300),
    _maxSpectrumFrames(48),
    _maxHarmonicCount(60),
    _maxHarmonicFrequency(16000),
    _regionsComputed(false),
    _pitchComputed(false),
    _harmonicsComputed(false),
    _spectrumComputed(false),
    _loudnessComputed(false),
    _loopComputed(false),
    _loopCorrelation(std::nan("")),
    _loopClickScore(std::nan(""))
{
    _source = data;
    _data.resize(_length);
    for (int i = 0; i < _length; i++)
        _data[i] = static_cast<double>(data[i]);
    _cumSquares = SampleUtils::cumulativeSquares(data);
    _looped = SampleUtils::isLooped(loopStart, loopEnd, static_cast<uint32_t>(_length)); // Single-cycle loops included
}

void SoundAnalyzer::setSecondChannel(const std::vector<float> &data)
{
    std::vector<float> copy = data;
    copy.resize(_length); // Same length, zeros if shorter
    _data2.resize(_length);
    for (int i = 0; i < _length; i++)
        _data2[i] = static_cast<double>(copy[i]);
    _cumSquares2 = SampleUtils::cumulativeSquares(copy);
}

double SoundAnalyzer::meanSquare(int start, int end) const
{
    if (end <= start)
        return 0;
    double value = (_cumSquares[end] - _cumSquares[start]) / (end - start);
    if (!_cumSquares2.empty())
        value = 0.5 * (value + (_cumSquares2[end] - _cumSquares2[start]) / (end - start));
    return value;
}

const FourierTransform &SoundAnalyzer::getFourierTransform(int size) const
{
    auto it = _fourierTransforms.find(size);
    if (it == _fourierTransforms.end())
        it = _fourierTransforms.emplace(size, FourierTransform(size)).first;
    return it->second;
}

//////////////////////////////////////////////////////////
/// REGIONS: onset, attack, steady part, noise floor  ///
//////////////////////////////////////////////////////////

void SoundAnalyzer::computeRegions()
{
    if (_regionsComputed)
        return;
    _regionsComputed = true;

    _peak = 0;
    _peakPosition = 0;
    for (int i = 0; i < _length; i++)
    {
        if (std::fabs(_data[i]) > _peak)
        {
            _peak = std::fabs(_data[i]);
            _peakPosition = i;
        }
    }

    // Onset and noise floor
    SampleUtils::NoiseReference noiseReference;
    _onset = static_cast<int>(SampleUtils::findOnset(_source, _sampleRate, _looped, _noiseFloorDb, &noiseReference));
    if (noiseReference == SampleUtils::NOISE_BEFORE_ONSET)
        _noiseReference = "before the onset";
    else if (noiseReference == SampleUtils::NOISE_AT_END)
        _noiseReference = "end of the sample";
    else
        _noiseReference = "";
    int hop = std::max(1, static_cast<int>(0.01 * _sampleRate));

    // Attack: end of the fast rise, i.e. the first point near the maximum (12 dB) where the level stops increasing
    // quickly (10 dB/s), robust to a later swell or a tremolo; start at 20 dB below the level reached
    int attackWindow = std::max(1, static_cast<int>(0.005 * _sampleRate));
    int attackHop = std::max(1, static_cast<int>(0.001 * _sampleRate));
    int attackEndLimit = std::min(_length, _onset + static_cast<int>(3 * _sampleRate));
    std::vector<double> e = rmsEnvelope(attackWindow, attackHop, _onset, attackEndLimit);
    std::vector<double> levels(e.size());
    for (int i = 0; i < e.size(); i++)
    {
        // Smoothing over 5 ms
        double sum = 0;
        int count = 0;
        for (int j = std::max(0, i - 2); j <= std::min(static_cast<int>(e.size()) - 1, i + 2); j++)
        {
            sum += e[j] * e[j];
            count++;
        }
        levels[i] = SampleUtils::toDb(std::sqrt(sum / count));
    }
    double maxLevel = -200;
    for (double level : levels)
        maxLevel = std::max(maxLevel, level);
    int slopeFrames = std::max(1, static_cast<int>(0.03 * _sampleRate / attackHop));
    double slopeDuration = static_cast<double>(slopeFrames * attackHop) / _sampleRate;
    int iEnd = static_cast<int>(levels.size()) - 1;
    for (int i = 0; i + slopeFrames < levels.size(); i++)
    {
        if (levels[i] >= maxLevel - 12 && (levels[i + slopeFrames] - levels[i]) / slopeDuration < 10)
        {
            iEnd = i;
            break;
        }
    }
    int iStart = 0;
    while (iStart < iEnd && levels[iStart] < levels[std::max(0, iEnd)] - 20)
        iStart++;
    _attackStart = std::min(_length - 1, _onset + iStart * attackHop + attackWindow / 2);
    _attackEnd = std::min(_length - 1, _onset + std::max(0, iEnd) * attackHop + attackWindow / 2);
    _attackEnd = std::max(_attackEnd, _attackStart);

    // Steady part: the loop, otherwise the steady part found by a segmentation of the envelope (the same as the loop
    // search of the editor), otherwise after the attack until the level drops by 15 dB (1.5 s max)
    uint32_t steadyStart, steadyEnd;
    _steadyPartFound = false;
    if (_looped && _loopEnd - _loopStart >= 0.02 * _sampleRate)
    {
        _steadyStart = _loopStart;
        _steadyEnd = _loopEnd;
    }
    else if (SampleUtils::findSteadyPart(_source, _sampleRate, steadyStart, steadyEnd) && steadyEnd > steadyStart)
    {
        _steadyStart = static_cast<int>(steadyStart);
        _steadyEnd = static_cast<int>(steadyEnd);
        _steadyPartFound = true;
    }
    else
    {
        _steadyStart = std::min(_length, _attackEnd + static_cast<int>(0.02 * _sampleRate));
        int steadyWindow = std::max(1, static_cast<int>(0.05 * _sampleRate));
        std::vector<double> env = rmsEnvelope(steadyWindow, hop, _steadyStart);
        double maxAfter = 0;
        int count300ms = static_cast<int>(0.3 * _sampleRate / hop);
        for (int i = 0; i < std::min(static_cast<int>(env.size()), count300ms); i++)
            maxAfter = std::max(maxAfter, env[i]);
        int endFrame = 0;
        while (endFrame < env.size() && SampleUtils::toDb(env[endFrame]) > SampleUtils::toDb(maxAfter) - 15)
            endFrame++;
        _steadyEnd = std::min(_length, std::min(_steadyStart + endFrame * hop + steadyWindow,
                                        _steadyStart + static_cast<int>(1.5 * _sampleRate)));
        if (_steadyEnd - _steadyStart < 0.05 * _sampleRate)
        {
            // Short sound: from the onset to the end
            _steadyStart = _onset;
            _steadyEnd = _length;
        }
    }
}

bool SoundAnalyzer::isLooped()
{
    return _looped;
}

//////////////////////
/// LEVELS        ///
//////////////////////

std::vector<double> SoundAnalyzer::kWeighted(const std::vector<double> &data) const
{
    // Coefficients of libebur128 (analog prototypes giving the ITU-R BS.1770 filters at 48 kHz)
    double fs = _sampleRate;
    double f0 = 1681.974450955533;
    double G = 3.999843853973347;
    double Q = 0.7071752369554196;
    double K = std::tan(PI * f0 / fs);
    double Vh = std::pow(10.0, G / 20.0);
    double Vb = std::pow(Vh, 0.4996667741545416);
    double a0 = 1.0 + K / Q + K * K;
    double b[3] = { (Vh + Vb * K / Q + K * K) / a0, 2.0 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0 };
    double a[3] = { 1.0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };

    f0 = 38.13547087602444;
    Q = 0.5003270373238773;
    K = std::tan(PI * f0 / fs);
    double hb[3] = { 1.0, -2.0, 1.0 };
    double ha[3] = { 1.0, 2.0 * (K * K - 1.0) / (1.0 + K / Q + K * K), (1.0 - K / Q + K * K) / (1.0 + K / Q + K * K) };

    // First stage (high shelf)
    int length = static_cast<int>(data.size());
    std::vector<double> result(length);
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    for (int i = 0; i < length; i++)
    {
        double x = data[i];
        double y = b[0] * x + b[1] * x1 + b[2] * x2 - a[1] * y1 - a[2] * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        result[i] = y;
    }

    // Second stage (high-pass)
    double u1 = 0, u2 = 0, z1 = 0, z2 = 0;
    for (int i = 0; i < length; i++)
    {
        double u = result[i];
        double z = hb[0] * u + hb[1] * u1 + hb[2] * u2 - ha[1] * z1 - ha[2] * z2;
        u2 = u1; u1 = u; z2 = z1; z1 = z;
        result[i] = z;
    }
    return result;
}

void SoundAnalyzer::computeLoudness()
{
    if (_loudnessComputed)
        return;
    _loudnessComputed = true;
    computeRegions();

    // Energy of the K-weighted channels, summed for a stereo signal (ITU-R BS.1770)
    std::vector<double> k = kWeighted(_data);
    std::vector<double> k2 = _data2.empty() ? std::vector<double>() : kWeighted(_data2);
    std::vector<double> cum(_length + 1);
    cum[0] = 0;
    for (int i = 0; i < _length; i++)
        cum[i + 1] = cum[i] + k[i] * k[i] + (k2.empty() ? 0 : k2[i] * k2[i]);
    auto loudness = [&](int start, int end) -> double {
        if (end <= start)
            return -200;
        double meanSquare = (cum[end] - cum[start]) / (end - start);
        return meanSquare > 0 ? -0.691 + 10 * std::log10(meanSquare) : -200;
    };

    _steadyLoudness = loudness(_steadyStart, _steadyEnd);

    // Momentary loudness (400 ms) and gated integrated loudness, blocks every 100 ms
    int block = static_cast<int>(0.4 * _sampleRate);
    int step = static_cast<int>(0.1 * _sampleRate);
    std::vector<double> blocks;
    if (_length < block)
        blocks.push_back(loudness(0, _length));
    else
        for (int start = 0; start + block <= _length; start += step)
            blocks.push_back(loudness(start, start + block));
    _momentaryMax = -200;
    for (double value : blocks)
        _momentaryMax = std::max(_momentaryMax, value);

    double sum = 0;
    int count = 0;
    for (double value : blocks)
    {
        if (value > -70)
        {
            sum += std::pow(10.0, (value + 0.691) / 10);
            count++;
        }
    }
    _integratedLoudness = -200;
    if (count > 0)
    {
        double relativeGate = -0.691 + 10 * std::log10(sum / count) - 10;
        sum = 0;
        count = 0;
        for (double value : blocks)
        {
            if (value > -70 && value > relativeGate)
            {
                sum += std::pow(10.0, (value + 0.691) / 10);
                count++;
            }
        }
        if (count > 0)
            _integratedLoudness = -0.691 + 10 * std::log10(sum / count);
    }
}

double SoundAnalyzer::truePeak(const std::vector<double> &data) const
{
    // Oversampling with a windowed sinc of 49 taps (as libebur128)
    int factor = _sampleRate < 96000 ? 4 : (_sampleRate < 192000 ? 2 : 1);
    int length = static_cast<int>(data.size());
    double peak = 0;
    for (int i = 0; i < length; i++)
        peak = std::max(peak, std::fabs(data[i]));
    if (factor == 1)
        return peak;

    const int taps = 49, half = 24;
    std::vector<double> filter(taps * factor);
    for (int phase = 0; phase < factor; phase++)
    {
        for (int j = 0; j < taps; j++)
        {
            double m = (j - half) - static_cast<double>(phase) / factor;
            double sinc = std::fabs(m) < 1e-12 ? 1.0 : std::sin(PI * m) / (PI * m);
            double window = 0.5 * (1 - std::cos(2 * PI * (j + static_cast<double>(phase) / factor) / (taps)));
            filter[phase * taps + j] = sinc * window;
        }
    }

    for (int i = half; i < length - half; i++)
    {
        for (int phase = 1; phase < factor; phase++)
        {
            double value = 0;
            const double * f = filter.data() + phase * taps;
            for (int j = 0; j < taps; j++)
                value += f[j] * data[i + j - half];
            peak = std::max(peak, std::fabs(value));
        }
    }
    return peak;
}

//////////////////////
/// PITCH         ///
//////////////////////

double SoundAnalyzer::yin(int start, int length, double fMin, double fMax, double &confidence) const
{
    confidence = 0;
    int tauMin = std::max(2, static_cast<int>(std::floor(_sampleRate / fMax)));
    int tauMax = static_cast<int>(std::ceil(_sampleRate / fMin));
    if (start < 0 || start + length + tauMax + 1 > _length || length < 16 || tauMax <= tauMin + 2)
        return 0;

    double energy0 = _cumSquares[start + length] - _cumSquares[start];
    if (energy0 < 1e-12 * length)
        return 0;

    // Cross-correlation of the window with the following signal
    int n = SampleUtils::nextPowerOfTwo(2 * length + tauMax + 1);
    std::vector<Complex> a(n, Complex(0)), b(n, Complex(0));
    for (int i = 0; i < length; i++)
        a[i] = _data[start + i];
    for (int i = 0; i < length + tauMax + 1; i++)
        b[i] = _data[start + i];
    const FourierTransform &fourierTransform = getFourierTransform(n);
    fourierTransform.transform(a, false);
    fourierTransform.transform(b, false);
    for (int i = 0; i < n; i++)
        a[i] = std::conj(a[i]) * b[i];
    fourierTransform.transform(a, true);

    // Cumulative mean normalized difference
    std::vector<double> cmndf(tauMax + 1);
    cmndf[0] = 1;
    double runningSum = 0;
    for (int tau = 1; tau <= tauMax; tau++)
    {
        double energyTau = _cumSquares[start + tau + length] - _cumSquares[start + tau];
        double d = std::max(0.0, energy0 + energyTau - 2 * a[tau].real());
        runningSum += d;
        cmndf[tau] = runningSum > 0 ? d * tau / runningSum : 1;
    }

    // First dip below the threshold, then the local minimum, otherwise the global minimum
    int best = -1;
    for (int tau = tauMin; tau < tauMax; tau++)
    {
        if (cmndf[tau] < 0.15)
        {
            while (tau + 1 < tauMax && cmndf[tau + 1] < cmndf[tau])
                tau++;
            best = tau;
            break;
        }
    }
    if (best < 0)
    {
        best = tauMin;
        for (int tau = tauMin; tau < tauMax; tau++)
            if (cmndf[tau] < cmndf[best])
                best = tau;
    }

    // The first dip may be a harmonic (dominant third harmonic of a clarinet or a cromorne): a multiple of this lag
    // giving a much deeper dip is the period
    for (int k = 2; k <= 6 && best * k + k < tauMax; k++)
    {
        // Fixed window around k × best (the bound must not follow the minimum found, which could leave the array), a
        // minimum on an edge being a slope towards another dip, not a dip at the multiple
        int center = best * k;
        int multiple = center;
        for (int tau = center - k; tau <= center + k; tau++)
            if (cmndf[tau] < cmndf[multiple])
                multiple = tau;
        if (multiple > center - k && multiple < center + k &&
            cmndf[multiple] < 0.5 * cmndf[best] && cmndf[multiple] < cmndf[best] - 0.05)
        {
            best = multiple;
            break;
        }
    }

    double shift = 0;
    if (best > 1 && best < tauMax)
    {
        double denominator = 2 * (cmndf[best - 1] - 2 * cmndf[best] + cmndf[best + 1]);
        if (std::fabs(denominator) > 1e-12)
            shift = std::clamp((cmndf[best - 1] - cmndf[best + 1]) / denominator, -1.0, 1.0);
    }
    confidence = std::clamp(1.0 - cmndf[best], 0.0, 1.0);
    return _sampleRate / (best + shift);
}

void SoundAnalyzer::getPitchRange(double &fMin, double &fMax) const
{
    if (_expectedFrequency > 0)
    {
        fMin = std::max(15.0, _expectedFrequency / 1.5);
        fMax = std::min(_sampleRate / 4.0, _expectedFrequency * 1.5);
    }
    else
    {
        // Whole range of the instruments, from a 32' organ pipe to the highest ranks of a mixture
        fMin = 16;
        fMax = _sampleRate / 4.0;
    }
}

void SoundAnalyzer::computePitch()
{
    if (_pitchComputed)
        return;
    _pitchComputed = true;
    computeRegions();
    _f0 = 0;
    _f0Confidence = 0;
    _driftCentsPerSecond = std::nan("");
    _stabilityCents = std::nan("");
    _vibratoRate = 0;
    _vibratoDepth = 0;
    _pitchFrames = 0;

    double fMin, fMax;
    getPitchRange(fMin, fMax);
    int tauMax = static_cast<int>(std::ceil(_sampleRate / fMin));
    int window = std::max(static_cast<int>(0.03 * _sampleRate), 3 * tauMax);

    int start = _steadyStart, end = _steadyEnd;
    if (end - start < window + tauMax + 2)
    {
        start = _onset;
        end = _length;
    }
    if (end - start < window + tauMax + 2)
    {
        window = (end - start - tauMax - 2) / 2;
        if (window < 2 * static_cast<int>(_sampleRate / fMax))
            return;
    }
    int lastStart = std::min(_length, end + tauMax) - window - tauMax - 1;
    int hop = std::max(static_cast<int>(0.01 * _sampleRate), (lastStart - start) / _maxPitchFrames + 1);

    std::vector<double> times, frequencies, confidences;
    for (int position = start; position <= lastStart; position += hop)
    {
        double confidence;
        double f = yin(position, window, fMin, fMax, confidence);
        if (f > 0 && confidence >= 0.6)
        {
            times.push_back(static_cast<double>(position + window / 2) / _sampleRate);
            frequencies.push_back(f);
            confidences.push_back(confidence);
        }
    }
    _pitchFrames = static_cast<int>(frequencies.size());
    if (frequencies.empty())
        return;

    _f0 = SampleUtils::median(frequencies);
    _f0Confidence = SampleUtils::median(confidences);

    // Track in cents, without the outliers (octave errors)
    std::vector<double> t, cents;
    for (int i = 0; i < frequencies.size(); i++)
    {
        double c = 1200 * std::log2(frequencies[i] / _f0);
        if (std::fabs(c) < 300)
        {
            t.push_back(times[i]);
            cents.push_back(c);
        }
    }
    if (cents.size() >= 3)
        _stabilityCents = SampleUtils::percentile(cents, 0.95) - SampleUtils::percentile(cents, 0.05);
    double slope, intercept;
    if (cents.size() >= 5 && t.back() - t.front() >= 0.2 && SampleUtils::linearRegression(t, cents, std::vector<double>(), slope, intercept))
        _driftCentsPerSecond = slope;

    double rate, amplitude;
    if (findModulation(t, cents, 3, 9, rate, amplitude) && amplitude >= 3)
    {
        _vibratoRate = rate;
        _vibratoDepth = amplitude;
    }
}

double SoundAnalyzer::estimatePitch(const std::vector<float> &data, uint32_t sampleRate, uint32_t start, uint32_t end, float &confidence)
{
    SoundAnalyzer analyzer(data, sampleRate, start, end, 0);
    analyzer.setMaxPitchFrames(8);
    analyzer.setMaxSpectrumFrames(8);
    double frequency = analyzer.getFundamental();
    confidence = frequency > 0 ? static_cast<float>(analyzer._f0Confidence) : 0.f;
    return frequency;
}

std::vector<Peak> SoundAnalyzer::computePeaks(const std::vector<float> &data, uint32_t sampleRate, uint32_t start, uint32_t end,
                                        std::vector<float> &spectrum, int &spectrumMax, int * key, int * correction, float * reliance)
{
    spectrumMax = -1;
    if (reliance != nullptr)
        *reliance = -1.0f;
    uint32_t length = static_cast<uint32_t>(data.size());
    if (length == 0 || sampleRate == 0)
        return std::vector<Peak>();

    // If there is no loop, the steady part (otherwise the most stable part) widened to 0.5 second if possible
    if (start == end || end > length)
    {
        SampleUtils::findSteadyPart(data, sampleRate, start, end);
        uint32_t minimum = std::min(length, sampleRate / 2);
        if (end < start + minimum)
        {
            int64_t position = (static_cast<int64_t>(start) + end) / 2 - minimum / 2;
            start = static_cast<uint32_t>(std::clamp(position, static_cast<int64_t>(0), static_cast<int64_t>(length - minimum)));
            end = start + minimum;
        }
    }
    if (end <= start)
    {
        start = 0;
        end = length;
    }

    // Pitch: YIN algorithm on the portion, refined with the harmonics
    float confidence;
    double frequency = estimatePitch(data, sampleRate, start, end, confidence);
    if (frequency > 0)
    {
        int closestKey, keyCorrection;
        SampleUtils::toKeyAndCorrection(SampleUtils::frequencyToKey(frequency), closestKey, keyCorrection);
        if (closestKey >= 0 && closestKey <= 127)
        {
            if (key != nullptr)
                *key = closestKey;
            if (correction != nullptr)
                *correction = keyCorrection;
            if (reliance != nullptr)
                *reliance = confidence;
        }
    }

    // Fourier transform of 0.5 second of the portion (repeated if shorter)
    if (end > sampleRate / 2 + start)
    {
        uint32_t offset = (end - sampleRate / 2 - start) / 2;
        start += offset;
        end -= offset;
    }
    std::vector<float> portion(data.cbegin() + static_cast<std::ptrdiff_t>(start), data.cbegin() + static_cast<std::ptrdiff_t>(end));
    while (portion.size() < 0.5 * sampleRate)
        portion.insert(portion.end(), data.cbegin() + static_cast<std::ptrdiff_t>(start), data.cbegin() + static_cast<std::ptrdiff_t>(end));
    spectrum = SampleUtils::getFourierTransform(portion);
    uint32_t fftSize = static_cast<uint32_t>(spectrum.size()) * 2;

    // Main peaks
    std::vector<uint32_t> maxima = SampleUtils::findMax(spectrum, 50, 0.05f);
    if (maxima.empty())
        return std::vector<Peak>();
    spectrumMax = static_cast<int>(maxima[0]);

    // Frequency and level of the peaks interpolated between the bins (parabola on the levels in dB)
    std::vector<double> frequencies, levels;
    double maxLevel = -1000;
    for (uint32_t index : maxima)
    {
        auto db = [&](uint32_t i) -> double { return 20 * std::log10(static_cast<double>(spectrum[static_cast<int>(i)]) + 1e-30); };
        double level;
        double offset = parabolicPeak(db(index - 1), db(index), db(index + 1), level); // findMax excludes the first and last bins
        frequencies.push_back((index + offset) * sampleRate / fftSize);
        levels.push_back(level);
        maxLevel = std::max(maxLevel, level);
    }

    std::vector<Peak> result;
    for (int i = 0; i < maxima.size(); i++)
    {
        int peakKey, peakCorrection;
        double fractionalKey = std::clamp(SampleUtils::frequencyToKey(frequencies[i]), 0.0, 128.0);
        SampleUtils::toKeyAndCorrection(fractionalKey, peakKey, peakCorrection);
        result.push_back(Peak(std::pow(10.0, (levels[i] - maxLevel) / 20), frequencies[i], peakKey, peakCorrection));
    }
    return result;
}

double SoundAnalyzer::getFundamental()
{
    computeHarmonics();
    return _refinedF0 > 0 ? _refinedF0 : _f0;
}

//////////////////////////
/// SPECTRUM          ///
//////////////////////////

std::vector<double> SoundAnalyzer::averagePowerSpectrum(int start, int end, int frameLength, int fftSize,
                                                    bool blackmanHarris, double &windowSum, double &windowSquareSum) const
{
    std::vector<double> window(frameLength);
    windowSum = 0;
    windowSquareSum = 0;
    for (int i = 0; i < frameLength; i++)
    {
        double x = 2 * PI * i / frameLength;
        window[i] = blackmanHarris ? 0.35875 - 0.48829 * std::cos(x) + 0.14128 * std::cos(2 * x) - 0.01168 * std::cos(3 * x) :
                                     0.5 - 0.5 * std::cos(x);
        windowSum += window[i];
        windowSquareSum += window[i] * window[i];
    }

    std::vector<double> power(fftSize / 2 + 1, 0.0);
    start = std::clamp(start, 0, _length);
    end = std::clamp(end, start, _length);
    if (end - start < frameLength)
        return power;

    int frameCount = std::min(_maxSpectrumFrames, (end - start - frameLength) / std::max(1, frameLength / 4) + 1);
    double step = frameCount > 1 ? static_cast<double>(end - start - frameLength) / (frameCount - 1) : 0;
    std::vector<Complex> buffer(fftSize);
    const FourierTransform &fourierTransform = getFourierTransform(fftSize);
    int channelCount = _data2.empty() ? 1 : 2;
    for (int frame = 0; frame < frameCount; frame++)
    {
        int position = start + static_cast<int>(frame * step);
        for (int channel = 0; channel < channelCount; channel++)
        {
            const std::vector<double> &data = channel == 0 ? _data : _data2;
            std::fill(buffer.begin(), buffer.end(), Complex(0));
            for (int i = 0; i < frameLength; i++)
                buffer[i] = data[position + i] * window[i];
            fourierTransform.transform(buffer, false);
            for (int k = 0; k <= fftSize / 2; k++)
                power[k] += std::norm(buffer[k]) / (frameCount * channelCount); // Mean power of the channels
        }
    }
    return power;
}

std::vector<double> SoundAnalyzer::getThirdOctaveFrequencies()
{
    std::vector<double> result;
    for (int i = -17; i <= 13; i++) // 20 Hz to 20 kHz
        result.push_back(1000.0 * std::pow(2.0, i / 3.0));
    return result;
}

std::vector<double> SoundAnalyzer::bandLevels(const std::vector<double> &power, int fftSize, const std::vector<double> &centers,
                                          double bandWidthOctave) const
{
    std::vector<double> result;
    double binWidth = static_cast<double>(_sampleRate) / fftSize;
    for (double center : centers)
    {
        double low = center * std::pow(2.0, -bandWidthOctave / 2);
        double high = center * std::pow(2.0, bandWidthOctave / 2);
        if (center >= _sampleRate / 2.0 || power.empty())
        {
            result.push_back(-200);
            continue;
        }
        int kLow = std::max(1, static_cast<int>(std::ceil(low / binWidth)));
        int kHigh = std::min(static_cast<int>(power.size()) - 1, static_cast<int>(std::floor(high / binWidth)));
        double sum = 0;
        if (kHigh < kLow)
        {
            // Band narrower than a bin: density of the closest bin
            int k = std::clamp(static_cast<int>(std::llround(center / binWidth)), 1, static_cast<int>(power.size()) - 1);
            sum = power[k] * (high - low) / binWidth;
        }
        else
            for (int k = kLow; k <= kHigh; k++)
                sum += power[k];
        result.push_back((sum > 0 ? 10 * std::log10(sum) : -200));
    }
    return result;
}

void SoundAnalyzer::computeSpectrum()
{
    if (_spectrumComputed)
        return;
    _spectrumComputed = true;
    computeRegions();
    _centroid = _spread = _skewness = _kurtosis = _rolloff85 = _rolloff95 = 0;
    _flatness = _flatnessHigh = _tilt = std::nan("");

    int start = _steadyStart, end = _steadyEnd;
    _fftSize = _sampleRate <= 48000 ? 2048 : (_sampleRate <= 96000 ? 4096 : 8192);
    if (end - start < _fftSize)
    {
        start = _onset;
        end = _length;
    }
    if (end - start < _fftSize)
        _fftSize = std::max(256, previousPowerOfTwo(end - start));
    if (end - start < _fftSize)
    {
        _power.clear();
        return;
    }
    _power = averagePowerSpectrum(start, end, _fftSize, _fftSize, false, _windowSum, _windowSquareSum);

    double binWidth = static_cast<double>(_sampleRate) / _fftSize;
    int kMin = std::max(1, static_cast<int>(std::ceil(20 / binWidth)));
    int kMax = std::min(static_cast<int>(_power.size()) - 1, static_cast<int>(20000 / binWidth));
    double total = 0;
    for (int k = kMin; k <= kMax; k++)
        total += _power[k];
    if (total <= 0)
        return;

    for (int k = kMin; k <= kMax; k++)
        _centroid += k * binWidth * _power[k] / total;
    for (int k = kMin; k <= kMax; k++)
    {
        double d = k * binWidth - _centroid;
        double p = _power[k] / total;
        _spread += d * d * p;
        _skewness += d * d * d * p;
        _kurtosis += d * d * d * d * p;
    }
    _spread = std::sqrt(_spread);
    if (_spread > 0)
    {
        _skewness /= _spread * _spread * _spread;
        _kurtosis /= _spread * _spread * _spread * _spread;
    }

    double cumulated = 0;
    for (int k = kMin; k <= kMax; k++)
    {
        cumulated += _power[k];
        if (_rolloff85 == 0 && cumulated >= 0.85 * total)
            _rolloff85 = k * binWidth;
        if (_rolloff95 == 0 && cumulated >= 0.95 * total)
        {
            _rolloff95 = k * binWidth;
            break;
        }
    }

    // Flatness (0 dB = white noise, very negative = tonal)
    auto flatness = [&](double fLow, double fHigh) -> double {
        int k1 = std::max(1, static_cast<int>(fLow / binWidth));
        int k2 = std::min(static_cast<int>(_power.size()) - 1, static_cast<int>(fHigh / binWidth));
        if (k2 - k1 < 8)
            return std::nan("");
        double logSum = 0, sum = 0;
        for (int k = k1; k <= k2; k++)
        {
            logSum += std::log(_power[k] + 1e-20);
            sum += _power[k];
        }
        int count = k2 - k1 + 1;
        return 10 * std::log10(std::exp(logSum / count) / (sum / count + 1e-20));
    };
    double fTop = std::min(16000.0, 0.95 * _sampleRate / 2);
    _flatness = flatness(20, fTop);
    if (fTop > 5000)
        _flatnessHigh = flatness(4000, fTop);

    // Tilt: regression of the third-octave levels between 100 Hz and 16 kHz
    std::vector<double> centers, selected, x, y;
    for (double f : getThirdOctaveFrequencies())
        if (f >= 100 && f <= std::min(16000.0, 0.9 * _sampleRate / 2))
            centers.push_back(f);
    std::vector<double> levels = bandLevels(_power, _fftSize, centers, 1.0 / 3);
    for (int i = 0; i < centers.size(); i++)
    {
        if (levels[i] > -150)
        {
            x.push_back(std::log2(centers[i]));
            y.push_back(levels[i]);
        }
    }
    double slope, intercept;
    if (x.size() >= 4 && SampleUtils::linearRegression(x, y, std::vector<double>(), slope, intercept))
        _tilt = slope;
}

double SoundAnalyzer::getSpectralCentroid()
{
    computeSpectrum();
    return _centroid;
}

std::vector<double> SoundAnalyzer::getThirdOctaveLevels()
{
    computeSpectrum();
    return bandLevels(_power, _fftSize, getThirdOctaveFrequencies(), 1.0 / 3);
}

std::vector<SoundAnalyzer::Partial> SoundAnalyzer::getPartials(int maxCount, double &startSeconds, double &endSeconds)
{
    computeRegions();
    std::vector<Partial> result;
    double sr = _sampleRate;
    int start = _attackEnd;
    if (_length - start < static_cast<int>(0.1 * sr))
        start = _onset;
    int length = std::min(_length - start, std::min(1 << 20, static_cast<int>(10 * sr)));
    startSeconds = start / sr;
    endSeconds = (start + std::max(0, length)) / sr;
    if (length < 1024 || maxCount <= 0)
        return result;

    // Blackman-Harris window (sidelobes at -92 dB) on the whole part, zero-padded 4 times for the interpolation, mean
    // power of the channels
    int fftSize = SampleUtils::nextPowerOfTwo(4 * length);
    int bins = fftSize / 2;
    int channelCount = _data2.empty() ? 1 : 2;
    std::vector<double> blackmanHarris(length);
    double windowSum = 0;
    for (int i = 0; i < length; i++)
    {
        double x = 2 * PI * i / length;
        blackmanHarris[i] = 0.35875 - 0.48829 * std::cos(x) + 0.14128 * std::cos(2 * x) - 0.01168 * std::cos(3 * x);
        windowSum += blackmanHarris[i];
    }
    std::vector<double> power(bins + 1, 0.0);
    {
        std::vector<Complex> buffer(fftSize);
        for (int channel = 0; channel < channelCount; channel++)
        {
            const std::vector<double> &data = channel == 0 ? _data : _data2;
            std::fill(buffer.begin(), buffer.end(), Complex(0));
            for (int i = 0; i < length; i++)
                buffer[i] = data[start + i] * blackmanHarris[i];
            getFourierTransform(fftSize).transform(buffer, false);
            for (int k = 0; k <= bins; k++)
                power[k] += std::norm(buffer[k]) / channelCount;
        }
    }
    std::vector<double> db(bins + 1);
    for (int k = 0; k <= bins; k++)
        db[k] = 10 * std::log10(power[k] + 1e-300);
    power.clear();

    // Local maxima over the main lobe of the window (4 bins of the window length on each side)
    double binWidth = sr / fftSize;
    int halfLobe = std::max(2, static_cast<int>(std::ceil(4.0 * fftSize / length)));
    int kMin = std::max(halfLobe + 1, static_cast<int>(std::ceil(10.0 / binWidth)));
    int kMax = std::min(bins - halfLobe - 1, static_cast<int>(0.95 * sr / 2 / binWidth));
    std::vector<std::pair<double, int> > candidates; // Level, bin
    double maxDb = -1e300;
    for (int k = kMin; k <= kMax; k++)
    {
        if (db[k] < db[k - 1] || db[k] < db[k + 1])
            continue;
        bool isMax = true;
        for (int j = k - halfLobe; j <= k + halfLobe && isMax; j++)
            if (db[j] > db[k])
                isMax = false;
        if (isMax)
        {
            candidates.emplace_back(db[k], k);
            maxDb = std::max(maxDb, db[k]);
        }
    }
    std::sort(candidates.begin(), candidates.end(), [](const std::pair<double, int> &a, const std::pair<double, int> &b) {
        return a.first > b.first;
    });

    // Strongest peaks standing out of their neighborhood (median of 10 main lobes on each side, the main lobe excluded)
    std::vector<int> selected;
    for (int i = 0; i < candidates.size() && selected.size() < maxCount; i++)
    {
        if (candidates[i].first < maxDb - 90)
            break;
        int k = candidates[i].second;
        std::vector<double> around;
        for (int j = std::max(1, k - 10 * halfLobe); j <= std::min(bins, k + 10 * halfLobe); j++)
            if (std::abs(j - k) > 2 * halfLobe)
                around.push_back(db[j]);
        if (around.empty() || candidates[i].first - SampleUtils::median(around) >= 10)
            selected.push_back(k);
    }
    std::sort(selected.begin(), selected.end());

    for (int k : selected)
    {
        Partial partial;
        double peakDb;
        double p = parabolicPeak(db[k - 1], db[k], db[k + 1], peakDb);
        partial.frequency = (k + p) * binWidth;
        partial.levelDb = 20 * std::log10(2 * std::sqrt(std::pow(10.0, peakDb / 10)) / windowSum + 1e-300);
        partial.bandHz = 0;
        partial.variationDb = std::nan("");
        partial.beatRate = std::nan("");
        partial.beatDepthDb = 0;
        result.push_back(partial);
    }

    // Level of each partial over time: complex demodulation and Hann window whose bandwidth excludes the closest partials
    for (int i = 0; i < result.size(); i++)
    {
        double nearest = 1e9;
        for (int j = 0; j < result.size(); j++)
            if (j != i)
                nearest = std::min(nearest, std::fabs(result[i].frequency - result[j].frequency));
        double band = std::clamp(nearest / 2, 1.0, 20.0);
        result[i].bandHz = band;
        int window = static_cast<int>(sr / band);
        int hop = std::max(1, window / 4);
        if (window < 16 || window > length / 2)
            continue;

        std::vector<double> hann(window);
        double hannSum = 0;
        for (int j = 0; j < window; j++)
        {
            hann[j] = 0.5 - 0.5 * std::cos(2 * PI * j / window);
            hannSum += hann[j];
        }
        // Amplitude of the partial in each channel, then the quadratic mean of the channels
        std::vector<double> squares;
        for (int channel = 0; channel < channelCount; channel++)
        {
            const std::vector<double> &data = channel == 0 ? _data : _data2;
            std::vector<Complex> rotated(length);
            Complex step = std::polar(1.0, -2 * PI * result[i].frequency / sr);
            Complex z(1, 0);
            for (int n = 0; n < length; n++)
            {
                rotated[n] = data[start + n] * z;
                z *= step;
                if ((n & 4095) == 4095)
                    z /= std::abs(z);
            }
            int frame = 0;
            for (int m = 0; m + window <= length; m += hop, frame++)
            {
                Complex sum(0);
                for (int j = 0; j < window; j++)
                    sum += rotated[m + j] * hann[j];
                double amplitude = 2 * std::abs(sum) / hannSum;
                if (channel == 0)
                    squares.push_back(amplitude * amplitude / channelCount);
                else
                    squares[frame] += amplitude * amplitude / channelCount;
            }
        }
        std::vector<double> times, amplitudes, levels;
        double meanAmplitude = 0;
        for (int frame = 0; frame < squares.size(); frame++)
        {
            double amplitude = std::sqrt(squares[frame]);
            times.push_back((frame * hop + window / 2) / sr);
            amplitudes.push_back(amplitude);
            levels.push_back(20 * std::log10(amplitude + 1e-12));
            meanAmplitude += amplitude;
        }
        if (levels.size() < 3 || meanAmplitude <= 0)
            continue;
        meanAmplitude /= amplitudes.size();
        result[i].variationDb = SampleUtils::percentile(levels, 0.95) - SampleUtils::percentile(levels, 0.05);

        // Periodic modulation of the amplitude (linear: the deep minima of a beat would give many harmonics in dB),
        // depth in dB between the maximum and the minimum of the modulation
        result[i].beatRate = 0;
        for (int j = 0; j < amplitudes.size(); j++)
            amplitudes[j] /= meanAmplitude;
        double minRate = std::max(0.1, 3.0 / std::max(1e-6, times.back() - times.front())); // 3 periods at least
        double maxRate = std::min(15.0, band / 2);
        double rate, amplitude;
        if (minRate < maxRate && findModulation(times, amplitudes, minRate, maxRate, rate, amplitude))
        {
            // Finer rate around the one found on a grid of 0.05 Hz, the search going below the lowest rate: a maximum
            // there is a slower variation than the analyzed duration can measure, not a modulation at the rate found
            std::vector<double> detrended = amplitudes;
            double slope, intercept;
            if (SampleUtils::linearRegression(times, detrended, std::vector<double>(), slope, intercept))
                for (int j = 0; j < detrended.size(); j++)
                    detrended[j] -= slope * times[j] + intercept;
            double resolution = 1.0 / (times.back() - times.front());
            double bestRate = rate;
            for (double f = std::max(0.02, rate - 0.05 - resolution); f <= std::min(maxRate, rate + 0.05); f += 0.001)
            {
                double a = componentAmplitude(times, detrended, f);
                if (a > amplitude)
                {
                    amplitude = a;
                    bestRate = f;
                }
            }
            // The modulation must also stand out clearly from the random fluctuations of the level: 4 times the median
            // amplitude of the rates searched
            std::vector<double> others;
            for (double f = minRate; f <= maxRate; f += 0.5 * resolution)
                others.push_back(componentAmplitude(times, detrended, f));
            if (bestRate >= minRate && !others.empty() && amplitude >= 4 * SampleUtils::median(others))
            {
                result[i].beatRate = bestRate;
                result[i].beatDepthDb = std::min(60.0, 20 * std::log10((1 + amplitude) / std::max(1e-3, 1 - amplitude)));
            }
        }
    }
    return result;
}

std::vector<double> SoundAnalyzer::getPitchTrack(double hopSeconds, double &firstTime)
{
    // Windows of 2 periods of the lowest frequency searched (20 ms at least)
    std::vector<double> track;
    double fMin, fMax;
    getPitchRange(fMin, fMax);
    int tauMax = static_cast<int>(std::ceil(_sampleRate / fMin));
    int window = std::max(static_cast<int>(0.02 * _sampleRate), 2 * tauMax);
    int hop = std::max(1, static_cast<int>(hopSeconds * _sampleRate));
    firstTime = static_cast<double>(window / 2) / _sampleRate;
    for (int position = 0; position + window + tauMax + 1 <= _length; position += hop)
    {
        double confidence;
        double f = yin(position, window, fMin, fMax, confidence);
        track.push_back(((f > 0 && confidence >= 0.6) ? f : 0));
    }
    return track;
}

//////////////////////////
/// HARMONICS         ///
//////////////////////////

void SoundAnalyzer::computeHarmonics()
{
    if (_harmonicsComputed)
        return;
    _harmonicsComputed = true;
    computePitch();
    _harmonics.clear();
    _inharmonicity = 0;
    _refinedF0 = 0;
    _hnr = std::nan("");
    if (_f0 <= 0)
        return;

    // Window long enough to separate the harmonics (8 periods for Blackman-Harris)
    int start = _steadyStart, end = _steadyEnd;
    int frameLength = std::clamp(SampleUtils::nextPowerOfTwo(static_cast<int>(8 * _sampleRate / _f0)), 2048, 65536);
    if (end - start < frameLength)
    {
        start = _onset;
        end = _length;
    }
    if (end - start < frameLength)
        frameLength = previousPowerOfTwo(end - start);
    if (frameLength < 512)
        return;
    _harmonicFftSize = 2 * frameLength;
    double windowSquareSum;
    _harmonicPower = averagePowerSpectrum(start, end, frameLength, _harmonicFftSize, true, _harmonicWindowSum, windowSquareSum);

    double binWidth = static_cast<double>(_sampleRate) / _harmonicFftSize;
    int lastBin = static_cast<int>(_harmonicPower.size()) - 2;
    auto db = [&](int k) -> double { return 10 * std::log10(_harmonicPower[std::clamp(k, 0, lastBin + 1)] + 1e-30); };

    // Peak around a predicted frequency
    auto findPeak = [&](int rank, double predicted, double halfWidth, double f0) -> Harmonic {
        Harmonic harmonic;
        harmonic.rank = rank;
        harmonic.frequency = predicted;
        harmonic.amplitude = 0;
        harmonic.found = false;
        int k1 = std::max(2, static_cast<int>(std::floor((predicted - halfWidth) / binWidth)));
        int k2 = std::min(lastBin, static_cast<int>(std::ceil((predicted + halfWidth) / binWidth)));
        if (k2 <= k1)
            return harmonic;
        int best = k1;
        for (int k = k1; k <= k2; k++)
            if (_harmonicPower[k] > _harmonicPower[best])
                best = k;
        if (best == k1 || best == k2)
            return harmonic; // Not a local maximum

        double peakDb;
        double p = parabolicPeak(db(best - 1), db(best), db(best + 1), peakDb);
        harmonic.frequency = (best + p) * binWidth;
        harmonic.amplitude = 2 * std::sqrt(std::pow(10.0, peakDb / 10)) / _harmonicWindowSum;

        // Prominence over the minimum around (half the distance to the next harmonics)
        int m1 = std::max(1, static_cast<int>((harmonic.frequency - f0 / 2) / binWidth));
        int m2 = std::min(lastBin, static_cast<int>((harmonic.frequency + f0 / 2) / binWidth));
        double minDb = peakDb;
        for (int k = m1; k <= m2; k++)
            minDb = std::min(minDb, db(k));
        harmonic.found = (peakDb - minDb >= 6);
        return harmonic;
    };

    // First pass on the first harmonics, then fit of the inharmonicity
    std::vector<double> x, y, w;
    double maxAmplitude = 0;
    std::vector<Harmonic> first;
    int firstCount = std::min(10, static_cast<int>(0.45 * _sampleRate / _f0));
    for (int h = 1; h <= firstCount; h++)
    {
        Harmonic harmonic = findPeak(h, h * _f0, _f0 / 3, _f0);
        first.push_back(harmonic);
        if (harmonic.found)
            maxAmplitude = std::max(maxAmplitude, harmonic.amplitude);
    }
    double weightedSum = 0, weights = 0;
    for (Harmonic harmonic : first)
    {
        if (harmonic.found && harmonic.amplitude > maxAmplitude * 0.003) // -50 dB
        {
            double ratio = harmonic.frequency / harmonic.rank;
            x.push_back(harmonic.rank * harmonic.rank);
            y.push_back(ratio * ratio);
            w.push_back(harmonic.amplitude * harmonic.amplitude);
            weightedSum += ratio * w.back();
            weights += w.back();
        }
    }
    double f0 = weights > 0 ? weightedSum / weights : _f0;
    double slope, intercept;
    if (x.size() >= 4 && SampleUtils::linearRegression(x, y, w, slope, intercept) && intercept > 0)
    {
        // Residuals with and without stretching of the partials
        double meanSquare = 0;
        for (int i = 0; i < y.size(); i++)
            meanSquare += w[i] * y[i] / weights;
        double rssHarmonic = 0, rssStretched = 0;
        for (int i = 0; i < y.size(); i++)
        {
            rssHarmonic += w[i] * (y[i] - meanSquare) * (y[i] - meanSquare);
            rssStretched += w[i] * (y[i] - slope * x[i] - intercept) * (y[i] - slope * x[i] - intercept);
        }
        double b = slope / intercept;
        if (b > 1e-6 && b < 0.05 && rssStretched < 0.25 * rssHarmonic)
        {
            _inharmonicity = b;
            f0 = std::sqrt(intercept);
        }
    }
    if (std::fabs(1200 * std::log2(f0 / _f0)) > 100)
        f0 = _f0; // Fit not reliable
    _refinedF0 = f0;

    // Second pass on all harmonics up to 16 kHz (by default)
    int count = std::min(_maxHarmonicCount, static_cast<int>(std::min(_maxHarmonicFrequency, 0.95 * _sampleRate / 2) / f0));
    for (int h = 1; h <= count; h++)
    {
        double predicted = h * f0 * std::sqrt(1 + _inharmonicity * h * h);
        if (predicted >= 0.95 * _sampleRate / 2)
            break;
        double halfWidth = std::min(f0 / 3 + 0.01 * predicted, f0 / 2.2);
        _harmonics.push_back(findPeak(h, predicted, halfWidth, f0));
    }
    double strongest = 0;
    for (Harmonic harmonic : _harmonics)
        if (harmonic.found)
            strongest = std::max(strongest, harmonic.amplitude);
    for (int i = 0; i < _harmonics.size(); i++)
        if (_harmonics[i].amplitude < strongest * 3.16e-5) // -90 dB
            _harmonics[i].found = false;

    // Harmonic to noise ratio: energy around the harmonics (main lobes) against the rest
    double total = 0, harmonicEnergy = 0;
    int kLow = std::max(1, static_cast<int>(0.5 * f0 / binWidth));
    int kHigh = std::min(lastBin, static_cast<int>(std::min(16000.0, 0.95 * _sampleRate / 2) / binWidth));
    std::vector<bool> inLobe(_harmonicPower.size(), false);
    for (Harmonic harmonic : _harmonics)
    {
        if (!harmonic.found)
            continue;
        int center = static_cast<int>(std::llround(harmonic.frequency / binWidth));
        for (int k = std::max(0, center - 8); k <= std::min(lastBin, center + 8); k++)
            inLobe[k] = true;
    }
    for (int k = kLow; k <= kHigh; k++)
    {
        total += _harmonicPower[k];
        if (inLobe[k])
            harmonicEnergy += _harmonicPower[k];
    }
    if (total > 0 && harmonicEnergy > 0)
        _hnr = 10 * std::log10(harmonicEnergy / std::max(total - harmonicEnergy, total * 1e-9));
}

double SoundAnalyzer::getHarmonicCentroid()
{
    computeHarmonics();
    double sum = 0, weightedSum = 0;
    for (Harmonic harmonic : _harmonics)
    {
        if (harmonic.found)
        {
            sum += harmonic.amplitude * harmonic.amplitude;
            weightedSum += harmonic.rank * harmonic.amplitude * harmonic.amplitude;
        }
    }
    return sum > 0 ? weightedSum / sum : std::nan("");
}

double SoundAnalyzer::getHarmonicTilt()
{
    computeHarmonics();
    std::vector<double> x, y;
    for (Harmonic harmonic : _harmonics)
    {
        if (harmonic.found)
        {
            x.push_back(std::log2(harmonic.rank));
            y.push_back(SampleUtils::toDb(harmonic.amplitude));
        }
    }
    double slope, intercept;
    if (x.size() >= 3 && SampleUtils::linearRegression(x, y, std::vector<double>(), slope, intercept))
        return slope;
    return std::nan("");
}

double SoundAnalyzer::getHnr()
{
    computeHarmonics();
    return _hnr;
}

double SoundAnalyzer::getInharmonicity()
{
    computeHarmonics();
    return _inharmonicity;
}

//////////////////////////
/// ENVELOPE          ///
//////////////////////////

double SoundAnalyzer::getAttackTime()
{
    computeRegions();
    return static_cast<double>(_attackEnd - _attackStart) / _sampleRate;
}

//////////////////////////
/// LOOP              ///
//////////////////////////

double SoundAnalyzer::lpcClickScore() const
{
    // Linear prediction of order 16 learnt before the end of the loop, residual across the junction
    const int order = 16;
    int window = std::min(static_cast<int>(0.02 * _sampleRate), _loopEnd - _loopStart);
    if (window < 4 * order || _loopEnd - window < 0)
        return std::nan("");

    std::vector<double> segment(window);
    for (int i = 0; i < window; i++)
        segment[i] = _data[_loopEnd - window + i] * (0.5 - 0.5 * std::cos(2 * PI * i / (window - 1)));
    double r[order + 1];
    for (int lag = 0; lag <= order; lag++)
    {
        r[lag] = 0;
        for (int i = lag; i < window; i++)
            r[lag] += segment[i] * segment[i - lag];
    }
    if (r[0] <= 0)
        return std::nan("");
    r[0] *= 1.0 + 1e-9;

    // Levinson-Durbin
    double a[order + 1] = { 1 };
    double errorPower = r[0];
    for (int i = 1; i <= order; i++)
    {
        double acc = r[i];
        for (int j = 1; j < i; j++)
            acc += a[j] * r[i - j];
        double k = -acc / errorPower;
        double previous[order + 1];
        std::copy(a, a + order + 1, previous);
        for (int j = 1; j < i; j++)
            a[j] = previous[j] + k * previous[i - j];
        a[i] = k;
        errorPower *= (1 - k * k);
        if (errorPower <= 0)
            return std::nan("");
    }

    // Signal heard: end of the loop then its beginning
    int after = std::min(window, _loopEnd - _loopStart);
    std::vector<double> y;
    for (int i = _loopEnd - window; i < _loopEnd; i++)
        y.push_back(_data[i]);
    for (int i = _loopStart; i < _loopStart + after; i++)
        y.push_back(_data[i]);
    std::vector<double> residual, before;
    double seamMax = 0;
    for (int n = order; n < y.size(); n++)
    {
        double e = y[n];
        for (int j = 1; j <= order; j++)
            e += a[j] * y[n - j];
        if (n < window - 3)
            before.push_back(std::fabs(e));
        else if (n <= window + 3)
            seamMax = std::max(seamMax, std::fabs(e));
    }
    double signalRms = std::sqrt(r[0] / window);
    double sigma = std::max(1.4826 * SampleUtils::median(before), 3.16e-3 * signalRms); // Residuals below -50 dB are inaudible
    if (sigma <= 0)
        return std::nan("");
    return 20 * std::log10(std::max(seamMax, 1e-12) / sigma);
}

void SoundAnalyzer::computeLoop()
{
    if (_loopComputed)
        return;
    _loopComputed = true;
    computeRegions();
    if (!_looped)
        return;

    const double sr = _sampleRate;
    const int length = _loopEnd - _loopStart;
    const double f0 = getFundamental();

    // Seam correlation: what precedes the loop start compared to what precedes the loop end
    int n = f0 > 0 ? static_cast<int>(2 * sr / f0) : 0;
    const int nMax = std::max(8, std::min(static_cast<int>(0.05 * sr), length / 2));
    n = std::clamp(n, std::min(static_cast<int>(0.005 * sr), nMax), nMax);
    double correlation = std::nan("");
    auto compareWindows = [&](int a, int b, int count) {
        double sab = 0, saa = 0, sbb = 0;
        for (int idx = 0; idx < count; idx++)
        {
            const double va = _data[a + idx], vb = _data[b + idx];
            sab += va * vb;
            saa += va * va;
            sbb += vb * vb;
        }
        if (saa > 0 && sbb > 0)
            correlation = sab / std::sqrt(saa * sbb);
    };
    if (_loopStart >= n)
        compareWindows(_loopEnd - n, _loopStart - n, n);
    else if (_loopEnd + n <= _length)
        compareWindows(_loopStart, _loopEnd, n);
    else if (_loopStart >= 8)
        compareWindows(_loopEnd - _loopStart, 0, _loopStart);
    _loopCorrelation = correlation;
    _loopClickScore = lpcClickScore();
}

double SoundAnalyzer::getLoopCorrelation()
{
    computeLoop();
    return _loopCorrelation;
}

//////////////////////////
/// QUALITY           ///
//////////////////////////

//////////////////////////
/// COMPARISON        ///
//////////////////////////

std::vector<SoundAnalyzer::Harmonic> SoundAnalyzer::getHarmonicList()
{
    computeHarmonics();
    return _harmonics;
}

double SoundAnalyzer::adjustExpectedFrequency(const std::vector<float> &data, uint32_t sampleRate, uint32_t loopStart,
                                              uint32_t loopEnd, double expected)
{
    if (expected <= 0 || data.empty())
        return expected;
    SoundAnalyzer analyzer(data, sampleRate, loopStart, loopEnd, expected);
    std::vector<Harmonic> harmonics = analyzer.getHarmonicList();
    if (harmonics.empty())
    {
        // Nothing around: pitch without prior
        SoundAnalyzer other(data, sampleRate, loopStart, loopEnd, 0);
        double fundamental = other.getFundamental();
        return fundamental > 0 ? fundamental : expected;
    }

    // Largest n such that the ranks that are not multiples of n carry less than 1% of the power
    double total = 0;
    for (Harmonic harmonic : harmonics)
        if (harmonic.found)
            total += harmonic.amplitude * harmonic.amplitude;
    if (total <= 0)
        return expected;
    int best = 1;
    for (int n = 2; n <= 8; n++)
    {
        double others = 0;
        int multiplesFound = 0;
        for (Harmonic harmonic : harmonics)
        {
            if (!harmonic.found)
                continue;
            if (harmonic.rank % n == 0)
                multiplesFound++;
            else
                others += harmonic.amplitude * harmonic.amplitude;
        }
        if (multiplesFound >= 2 && others < 0.01 * total)
            best = n;
    }
    return best == 1 ? expected : best * analyzer.getFundamental();
}

int SoundAnalyzer::harmonicCount()
{
    computeHarmonics();
    int count = 0;
    for (Harmonic harmonic : _harmonics)
        if (harmonic.found)
            count++;
    return count;
}

double SoundAnalyzer::harmonicEnvelopeDb(double frequency)
{
    // Levels of the harmonic peaks relative to the strongest one, interpolated on a logarithmic frequency scale
    computeHarmonics();
    double strongest = 0;
    for (Harmonic harmonic : _harmonics)
        if (harmonic.found)
            strongest = std::max(strongest, harmonic.amplitude);
    int previous = -1;
    for (int i = 0; i < _harmonics.size(); i++)
    {
        if (!_harmonics[i].found)
            continue;
        if (_harmonics[i].frequency >= frequency)
        {
            double level = SampleUtils::toDb(_harmonics[i].amplitude / strongest);
            if (previous < 0)
                return std::fabs(_harmonics[i].frequency - frequency) < 1e-9 ? level : std::nan("");
            double previousLevel = SampleUtils::toDb(_harmonics[previous].amplitude / strongest);
            double ratio = std::log(frequency / _harmonics[previous].frequency) /
                           std::log(_harmonics[i].frequency / _harmonics[previous].frequency);
            return previousLevel + ratio * (level - previousLevel);
        }
        previous = i;
    }
    return std::nan("");
}

double SoundAnalyzer::getSteadyLoudness()
{
    computeLoudness();
    return _steadyLoudness;
}

double SoundAnalyzer::getMomentaryMaxLoudness()
{
    computeLoudness();
    return _momentaryMax;
}

//////////////////////////
/// STEREO            ///
//////////////////////////

//////////////////////////
/// IMAGES            ///
//////////////////////////



SoundAnalyzer::AnalysisSummary SoundAnalyzer::getSummary()
{
    computeRegions();
    computeLoudness();
    computePitch();
    computeSpectrum();
    computeHarmonics();
    computeLoop();

    AnalysisSummary summary;
    summary.durationSeconds = getDuration();
    summary.peakDbfs = SampleUtils::toDb(_peak);
    summary.rmsDbfs = SampleUtils::toDb(std::sqrt(meanSquare(0, _length)));
    summary.steadyLufs = _steadyLoudness;
    summary.fundamentalHz = _f0;
    summary.pitchConfidence = _f0Confidence;
    summary.attackMs = (_attackEnd > _attackStart && _sampleRate > 0) ? (1000.0 * (_attackEnd - _attackStart) / _sampleRate) : 0.0;
    summary.spectralCentroidHz = _centroid;
    summary.hnrDb = _hnr;
    summary.loopCorrelation = _loopCorrelation;
    summary.clickScoreDb = _loopClickScore;
    summary.isLooped = _looped;
    return summary;
}

SoundAnalyzer::LoopReport SoundAnalyzer::getLoopReport()
{
    computeLoop();
    LoopReport report;
    report.looped = _looped;
    report.start = static_cast<uint32_t>(std::max(0, _loopStart));
    report.end = static_cast<uint32_t>(std::max(0, _loopEnd));
    report.correlation = _loopCorrelation;
    report.clickScoreDb = _loopClickScore;
    return report;
}
