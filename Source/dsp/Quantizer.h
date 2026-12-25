// =============================================================================
//  CORROTTI BITCRUSH - Quantizer.h
//  Multi-mode quantizer with fractional bit depth, dither, 2nd order noise
//  shaping and bit-flip corruption. Computed in double precision so 24/32 bit
//  settings are numerically clean.
// =============================================================================
#pragma once

#include "DspUtil.h"

namespace corrotti::dsp
{

enum QuantMode  { qmRound = 0, qmMidRise, qmTruncate, qmFloor, qmMuLaw, qmFloat, kNumQuantModes };
enum DitherMode { dtOff = 0, dtRect, dtTpdf, dtGauss, dtShaped, kNumDitherModes };

struct QuantConfig
{
    double step = 1.0, invStep = 1.0, mantStep = 0.5, invMantStep = 2.0;
    float  bits = 32.0f;
    int    mode = qmRound;
    int    dither = dtOff;
    bool   active = false;
    int    flipRange = 8;   // number of top bits that can be flipped
    int    topBit = 31;

    void set (float effectiveBits, int quantMode, int ditherMode) noexcept
    {
        bits    = std::clamp (effectiveBits, 1.0f, 32.0f);
        mode    = std::clamp (quantMode, 0, kNumQuantModes - 1);
        dither  = std::clamp (ditherMode, 0, kNumDitherModes - 1);
        active  = bits < 31.5f;
        step    = std::exp2 (1.0 - (double) bits);    // full scale is [-1, 1]
        invStep = 1.0 / step;
        mantStep    = std::exp2 (-(double) bits);
        invMantStep = 1.0 / mantStep;
        const int nb = std::max (1, (int) std::ceil (bits - 1.0e-4f));
        topBit    = nb - 1;
        flipRange = std::min (nb, 8);
    }
};

struct QuantChannelState
{
    double e1 = 0.0, e2 = 0.0;
    void reset() noexcept { e1 = e2 = 0.0; }
};

namespace qdetail
{
    constexpr double kMu      = 255.0;
    constexpr double kLogMu1  = 5.5451774444795623;   // log(1 + 255)

    inline double compress (double x) noexcept
    {
        const double a = std::log1p (kMu * std::abs (x)) / kLogMu1;
        return x < 0.0 ? -a : a;
    }
    inline double expand (double c) noexcept
    {
        const double a = std::expm1 (std::abs (c) * kLogMu1) / kMu;
        return c < 0.0 ? -a : a;
    }

    inline double grid (double v, double step, double invStep, int mode) noexcept
    {
        const double t = v * invStep;
        switch (mode)
        {
            case qmMidRise:  return step * (std::floor (std::min (t, invStep - 1.0e-9)) + 0.5);   // codes -N .. N-1
            case qmTruncate: return step * std::trunc (t);
            case qmFloor:    return step * std::floor (t);
            default:         return step * std::floor (t + 0.5);
        }
    }

    inline double floatQuant (double x, double mantStep, double invMantStep, double ditherUnits) noexcept
    {
        if (x == 0.0) return 0.0;
        int e = 0;
        const double m = std::frexp (x, &e);   // 0.5 <= |m| < 1
        if (e < -15) return 0.0;               // 4 bit exponent range -> flush tiny values
        const double mq = mantStep * std::floor (m * invMantStep + 0.5 + ditherUnits);
        return std::ldexp (mq, e);
    }
}

/** Mid-rise has no zero level: its outermost level sits half a step below full scale.
    Re-normalise so 1 bit = a full scale square wave (+-1). */
inline double midRiseNorm (double step) noexcept { return 1.0 / (1.0 - 0.5 * step); }

/** Pure transfer curve (no dither / state), used by the GUI quantisation display. */
inline double quantizeTransfer (double x, float bits, int mode) noexcept
{
    QuantConfig c;
    c.set (bits, mode, dtOff);
    if (! c.active) return x;
    x = std::clamp (x, -1.0, 1.0);
    if (c.mode == qmFloat)  return qdetail::floatQuant (x, c.mantStep, c.invMantStep, 0.0);
    if (c.mode == qmMuLaw)  return qdetail::expand (std::clamp (qdetail::grid (qdetail::compress (x), c.step, c.invStep, qmRound), -1.0, 1.0));
    const double q = qdetail::grid (x, c.step, c.invStep, c.mode);
    return c.mode == qmMidRise ? q * midRiseNorm (c.step) : q;
}

/**
    Quantise one sample.
    flip: if true, one bit of the integer code is inverted (Bit Flip glitch).
*/
inline float quantize (float input, const QuantConfig& c, QuantChannelState& st, Rng& rng, bool flip) noexcept
{
    if (! c.active)
        return input;

    const double x = std::clamp ((double) input, -1.0, 1.0);   // converter full scale

    double d = 0.0;
    switch (c.dither)
    {
        case dtRect:   d = (double) rng.uni() - 0.5; break;
        case dtTpdf:
        case dtShaped: d = (double) rng.uni() + (double) rng.uni() - 1.0; break;
        case dtGauss:  d = (double) rng.gauss() * 0.5; break;
        default: break;
    }

    if (c.mode == qmFloat)
    {
        double y = qdetail::floatQuant (x, c.mantStep, c.invMantStep, d);
        if (flip && y != 0.0)
        {
            int e = 0;
            const double m = std::frexp (y, &e);
            auto code = (long long) std::llround (std::abs (m) * c.invMantStep);
            const int k = std::max (0, c.topBit - rng.below (std::max (1, c.flipRange)));
            code ^= (1ll << k);
            y = std::ldexp ((double) code * c.mantStep * (m < 0.0 ? -1.0 : 1.0), e);
        }
        return (float) std::clamp (y, -1.0, 1.0);
    }

    const bool   muLaw = (c.mode == qmMuLaw);
    const int    gridMode = muLaw ? (int) qmRound : c.mode;
    const double u = muLaw ? qdetail::compress (x) : x;

    double v = u;
    if (c.dither == dtShaped)
        v = u - (2.0 * st.e1 - st.e2);     // NTF = (1 - z^-1)^2

    double q = qdetail::grid (v + d * c.step, c.step, c.invStep, gridMode);

    if (flip)
    {
        const bool midRise = (gridMode == qmMidRise);
        auto code = (long long) (midRise ? std::floor (q * c.invStep) : std::llround (q * c.invStep));
        // favour the lower of the audible top bits, occasionally hit the MSB
        const float r = std::sqrt (rng.uni());
        const int k = std::max (0, c.topBit - (int) (r * (float) c.flipRange));
        code ^= (1ll << k);
        q = c.step * ((double) code + (midRise ? 0.5 : 0.0));
    }

    if (c.dither == dtShaped)
    {
        const double e = std::clamp (q - v, -4.0 * c.step, 4.0 * c.step);
        st.e2 = st.e1;
        st.e1 = e;
    }

    double y = muLaw ? qdetail::expand (std::clamp (q, -1.0, 1.0)) : q;
    if (gridMode == qmMidRise)
        y *= midRiseNorm (c.step);
    return (float) std::clamp (y, -1.5, 1.5);
}

} // namespace corrotti::dsp
