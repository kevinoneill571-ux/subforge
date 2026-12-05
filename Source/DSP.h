#pragma once

#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <cmath>

namespace sf
{
inline float dbToGain (float db) noexcept { return std::exp (db * 0.115129254649702f); }
inline float gainToDb (float g) noexcept  { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }

// One-pole smoothing coefficient for a time constant in milliseconds
// Crossovers: either can sit anywhere in 20 Hz..20 kHz, but they never overlap.
// The two lines may touch (an empty Low band) but the low crossover can never pass the high one.
constexpr float kMinFreq = 20.0f, kMaxFreq = 20000.0f, kMinCrossoverGap = 1.0f;

inline std::pair<float, float> clampCrossovers (float lo, float hi, double sr = 0.0) noexcept
{
    const float top = sr > 0.0 ? std::min (kMaxFreq, (float) (sr * 0.45)) : kMaxFreq;
    lo = juce::jlimit (kMinFreq, top / kMinCrossoverGap, lo);
    hi = juce::jlimit (lo * kMinCrossoverGap, top, hi);
    return { lo, hi };
}

inline float timeCoef (float ms, double sr) noexcept
{
    return ms <= 0.0f ? 0.0f : (float) std::exp (-1.0 / ((double) ms * 0.001 * sr));
}

//==============================================================================
// Per-band dynamics, modelled on a multiband "above / below" design:
//   above threshold -> downward compression (soft knee)
//   below threshold -> upward compression (pulls quiet tails / sustain up)
struct BandParams
{
    float aboveThr = -12.0f, aboveRatio = 1.0f;
    float belowThr = -30.0f, belowRatio = 1.0f;
    float attackMs = 10.0f, releaseMs = 150.0f;
    float gainDb = 0.0f, amount = 1.0f;
    bool bypass = false;
};

class BandDynamics
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        gain.reset (sr, 0.03);
        reset();
    }

    void reset()
    {
        env = 0.0f;
        gain.setCurrentAndTargetValue (gain.getTargetValue());
        meterDb.store (0.0f);
    }

    static float computeGainDb (float x, const BandParams& p) noexcept
    {
        float g = 0.0f;

        // Downward, soft knee
        if (p.aboveRatio > 1.0001f)
        {
            constexpr float W = 6.0f;
            const float d = x - p.aboveThr;
            const float slope = 1.0f / p.aboveRatio - 1.0f;

            if (2.0f * d > W)        g += slope * d;
            else if (2.0f * d > -W)  { const float k = d + W * 0.5f; g += slope * k * k / (2.0f * W); }
        }

        // Upward compression below threshold, with a noise floor so silence is not boosted
        if (p.belowRatio > 1.0001f)
        {
            const float u = p.belowThr - x;
            if (u > 0.0f)
            {
                float up = std::min (u * (1.0f - 1.0f / p.belowRatio), 24.0f);
                const float fade = juce::jlimit (0.0f, 1.0f, (x + 80.0f) / 20.0f); // -80..-60 dB
                g += up * fade;
            }
        }
        return g;
    }

    void process (float* l, float* r, int n, const BandParams& p) noexcept
    {
        const float aA = timeCoef (p.attackMs, sr);
        const float aR = timeCoef (p.releaseMs, sr);
        gain.setTargetValue (p.gainDb);

        float meter = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float det = std::abs (l[i]);
            if (r != nullptr) det = std::max (det, std::abs (r[i]));

            env = det > env ? aA * env + (1.0f - aA) * det
                            : aR * env + (1.0f - aR) * det;

            float dyn = 0.0f;
            if (! p.bypass)
                dyn = computeGainDb (gainToDb (env), p) * p.amount;

            const float g = dbToGain (dyn + gain.getNextValue());
            l[i] *= g;
            if (r != nullptr) r[i] *= g;

            if (std::abs (dyn) > std::abs (meter)) meter = dyn;
        }
        meterDb.store (meter);
    }

    std::atomic<float> meterDb { 0.0f };

private:
    double sr = 44100.0;
    float env = 0.0f;
    juce::SmoothedValue<float> gain;
};

//==============================================================================
// Harmonic generator for the sub band: makes 2nd/3rd harmonics of the sub so it
// translates on small speakers. Level-independent (homogeneous) shaping.
class SubHarmonics
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlock, 2 };
        for (auto* f : { &hp1, &hp2 }) { f->prepare (spec); f->setType (juce::dsp::StateVariableTPTFilterType::highpass); }
        lp.prepare (spec);
        lp.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
        lp.setCutoffFrequency (1400.0f);
        reset();
    }

    void reset()
    {
        hp1.reset(); hp2.reset(); lp.reset();
        env[0] = env[1] = 0.0f;
    }

    // Adds generated harmonics of (l, r) back into (l, r)
    void process (float* l, float* r, int n, float amount, float cutoffHz) noexcept
    {
        if (amount <= 0.0001f) return;

        const float nyq = (float) (sr * 0.45);
        const float fc = juce::jlimit (20.0f, nyq * 0.25f, cutoffHz);
        hp1.setCutoffFrequency (fc);
        hp2.setCutoffFrequency (fc);
        lp.setCutoffFrequency (std::min (nyq, std::max (1400.0f, fc * 6.0f)));
        const float rel = timeCoef (60.0f, sr);
        const float mix = amount * 1.6f;

        float* chans[2] = { l, r };
        for (int c = 0; c < 2; ++c)
        {
            float* x = chans[c];
            if (x == nullptr) continue;

            for (int i = 0; i < n; ++i)
            {
                const float s = x[i];
                const float a = std::abs (s);
                env[c] = std::max (a, env[c] * rel);
                const float e = env[c] + 1.0e-5f;
                const float nrm = juce::jlimit (-1.5f, 1.5f, s / e);

                // Full-wave rectification (even, octave-up) + cubic (odd) -- both scale linearly with level
                float h = 0.7f * a + 0.9f * e * nrm * nrm * nrm;

                h = hp1.processSample (c, h);
                h = hp2.processSample (c, h);
                h = lp.processSample (c, h);
                x[i] = s + mix * h;
            }
        }
    }

private:
    double sr = 44100.0;
    juce::dsp::StateVariableTPTFilter<float> hp1, hp2, lp;
    float env[2] {};
};

//==============================================================================
// 1176-style FET compressor model.
//  - Fixed threshold: drive it with Input, make up with Output
//  - Attack 800us..20us, release 1.1s..50ms (knobs 1..7, 7 = fastest, like the hardware)
//  - Ratios 4/8/12/20 and "All buttons" (over-compression + extra grit)
//  - Program-dependent release, FET/class-A colouration that grows with gain reduction
struct FetParams
{
    float inputDb = 0.0f, outputDb = 0.0f;
    float attackKnob = 3.0f, releaseKnob = 5.0f;
    int ratioMode = 0; // 0:4 1:8 2:12 3:20 4:All
    float mix = 1.0f;
};

class FetCompressor
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        dcCoef = 1.0f - (float) (juce::MathConstants<double>::twoPi * 8.0 / sr);
        reset();
    }

    void reset()
    {
        gDb = 0.0f;
        dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.0f;
        meterDb.store (0.0f);
    }

    void process (float* l, float* r, int n, const FetParams& p) noexcept
    {
        static constexpr float thr[]   = { -20.0f, -17.0f, -15.0f, -13.0f, -17.0f };
        static constexpr float ratio[] = {   4.0f,   8.0f,  12.0f,  20.0f,  20.0f };
        static constexpr float knee[]  = {  10.0f,   8.0f,   6.0f,   4.0f,   6.0f };

        const int m = juce::jlimit (0, 4, p.ratioMode);
        const bool allButtons = (m == 4);
        const float T = thr[m], R = ratio[m], W = knee[m];
        const float slope = 1.0f / R - 1.0f;

        const float attackSec  = 800.0e-6f * std::pow (20.0f / 800.0f, (juce::jlimit (1.0f, 7.0f, p.attackKnob) - 1.0f) / 6.0f);
        const float releaseSec = 1.1f * std::pow (0.05f / 1.1f, (juce::jlimit (1.0f, 7.0f, p.releaseKnob) - 1.0f) / 6.0f);
        const float aA = timeCoef (attackSec * 1000.0f * (allButtons ? 1.4f : 1.0f), sr);

        const float inG = dbToGain (p.inputDb);
        const float outG = dbToGain (p.outputDb);
        const float mix = juce::jlimit (0.0f, 1.0f, p.mix);

        float meter = 0.0f;
        float* chans[2] = { l, r };

        for (int i = 0; i < n; ++i)
        {
            const float dryL = l[i];
            const float dryR = r != nullptr ? r[i] : 0.0f;

            const float xl = dryL * inG;
            const float xr = dryR * inG;
            const float det = std::max (std::abs (xl), std::abs (xr));
            const float x = gainToDb (det);

            // Static curve
            const float d = x - T;
            float target = 0.0f;
            if (2.0f * d > W)        target = slope * d;
            else if (2.0f * d > -W)  { const float k = d + W * 0.5f; target = slope * k * k / (2.0f * W); }
            if (allButtons && d > 0.0f) target -= 0.15f * d;           // over-compression dip
            target = std::max (target, -40.0f);

            // Ballistics with program-dependent release: deeper GR recovers more slowly
            if (target < gDb)
                gDb = target + aA * (gDb - target);
            else
            {
                const float relMs = releaseSec * 1000.0f * (1.0f + std::min (1.0f, -gDb / 15.0f) * 1.5f);
                const float aR = timeCoef (relMs, sr);
                gDb = target + aR * (gDb - target);
            }
            meter = std::min (meter, gDb);

            const float g = dbToGain (gDb);
            const float grAmt = juce::jlimit (0.0f, 1.0f, -gDb / 20.0f);
            const float even = 0.03f + 0.22f * grAmt + (allButtons ? 0.25f : 0.0f);
            const float drive = 1.0f + 0.3f * grAmt + (allButtons ? 0.4f : 0.0f);

            float y[2] = { xl * g, xr * g };
            for (int c = 0; c < 2; ++c)
            {
                if (chans[c] == nullptr) continue;
                float s = y[c];
                s = s + even * s * s;                                    // FET even-order asymmetry
                s = 1.4f * std::tanh (s * drive / 1.4f) / drive * (1.0f + 0.15f * grAmt); // output stage
                // DC blocker (the asymmetry adds DC)
                const float o = s - dcX[c] + dcCoef * dcY[c];
                dcX[c] = s; dcY[c] = o;
                const float dry = c == 0 ? dryL : dryR;
                chans[c][i] = dry + mix * (o * outG - dry);
            }
        }
        meterDb.store (meter);
    }

    std::atomic<float> meterDb { 0.0f };

private:
    double sr = 44100.0;
    float gDb = 0.0f;
    float dcCoef = 0.999f;
    float dcX[2] {}, dcY[2] {};
};
} // namespace sf
