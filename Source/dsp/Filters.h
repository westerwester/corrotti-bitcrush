// =============================================================================
//  CORROTTI BITCRUSH - Filters.h
//  Topology-preserving-transform state variable filter (Zavalishin / Cytomic).
//  Unconditionally stable under fast modulation.
// =============================================================================
#pragma once

#include "DspUtil.h"

namespace corrotti::dsp
{

enum FilterType { ftLowPass = 0, ftHighPass = 1, ftBandPass = 2 };

struct SvfCoeffs
{
    float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, k = 1.4142f;

    void set (double cutoffHz, double q, double sampleRate) noexcept
    {
        cutoffHz = std::clamp (cutoffHz, 5.0, sampleRate * 0.49);
        const double g = std::tan (kPi * cutoffHz / sampleRate);
        const double kk = 1.0 / std::max (0.05, q);
        const double A1 = 1.0 / (1.0 + g * (g + kk));
        a1 = (float) A1;
        a2 = (float) (g * A1);
        a3 = (float) (g * g * A1);
        k  = (float) kk;
    }
};

struct SvfState
{
    float ic1 = 0.0f, ic2 = 0.0f;
    void reset() noexcept { ic1 = ic2 = 0.0f; }

    /** returns the selected response; band-pass is peak-normalised (0 dB at centre). */
    inline float process (float v0, const SvfCoeffs& c, int type) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = c.a1 * ic1 + c.a2 * v3;
        const float v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        switch (type)
        {
            case ftHighPass: return v0 - c.k * v1 - v2;
            case ftBandPass: return c.k * v1;
            case ftLowPass:
            default:         return v2;
        }
    }

    inline float lowpass (float v0, const SvfCoeffs& c) noexcept { return process (v0, c, ftLowPass); }
};

/** resonance 0..1 -> Q (0.6 .. ~18) with a musical curve */
inline double resonanceToQ (double res) noexcept
{
    res = std::clamp (res, 0.0, 1.0);
    return 0.6 + res * res * 17.4;
}

/** One-pole DC blocker. */
struct DcBlocker
{
    float r = 0.9995f, x1 = 0.0f, y1 = 0.0f;
    void prepare (double sr, double hz = 8.0) noexcept { r = (float) std::exp (-kTwoPi * hz / sr); reset(); }
    void reset() noexcept { x1 = y1 = 0.0f; }
    inline float process (float x) noexcept
    {
        const float y = x - x1 + r * y1;
        x1 = x; y1 = y;
        return y;
    }
};

} // namespace corrotti::dsp
