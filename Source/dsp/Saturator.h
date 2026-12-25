// =============================================================================
//  CORROTTI BITCRUSH - Saturator.h
//  Input drive stage. Runs inside the oversampled domain.
// =============================================================================
#pragma once

#include "DspUtil.h"

namespace corrotti::dsp
{

enum DriveMode { dmClean = 0, dmSoft, dmHard, dmAnalog, dmDigital, dmExtreme, kNumDriveModes };

namespace detail
{
    constexpr float kAnalogBias   = 0.18f;
    // tanh(bias) and the small signal slope normaliser for the analog curve
    constexpr float kAnalogTanhBias = 0.17808120f;                       // tanh(0.18)
    constexpr float kAnalogNorm     = 1.0f / (1.0f - kAnalogTanhBias * kAnalogTanhBias);
    constexpr float analogTanhBias() noexcept { return kAnalogTanhBias; }
    constexpr float analogNorm() noexcept     { return kAnalogNorm; }

    inline float softKneeClip (float v) noexcept
    {
        // hard clip at 1 with a short cubic knee starting at 0.85
        const float a = std::abs (v);
        if (a <= 0.85f) return v;
        if (a >= 1.15f) return v > 0.0f ? 1.0f : -1.0f;
        const float t = (a - 0.85f) / 0.3f;                 // 0..1
        const float y = 0.85f + 0.15f * (2.0f * t - t * t); // smooth join, ends at 1.0 with zero slope
        return v > 0.0f ? y : -y;
    }

    inline float triangleFold (float v) noexcept
    {
        const float p = v + 1.0f;
        const float m = p - 4.0f * std::floor (p * 0.25f);   // [0,4)
        return 1.0f - std::abs (m - 2.0f);
    }

    inline float wrapOverflow (float v) noexcept
    {
        // two's complement style overflow: values beyond full scale wrap around
        return v - 2.0f * std::floor ((v + 1.0f) * 0.5f);
    }
}

/** x: input, gain: linear drive gain (>= 1). Mode Clean is exactly linear. */
inline float saturate (float x, int mode, float gain) noexcept
{
    const float v = x * gain;
    switch (mode)
    {
        case dmSoft:    return std::tanh (v);
        case dmHard:    return detail::softKneeClip (v);
        case dmAnalog:
        {
            const float tb = detail::analogTanhBias();
            return (std::tanh (v + detail::kAnalogBias) - tb) * detail::analogNorm() * 0.86f;
        }
        case dmDigital: return detail::triangleFold (v * 1.25f);
        case dmExtreme:
        {
            // brutal: hard-driven tanh body + overflow wrap of the pushed signal
            const float w = detail::wrapOverflow (v * 3.0f);
            const float t = std::tanh (v * 4.0f);
            return 0.65f * w + 0.35f * t;
        }
        case dmClean:
        default:        return v;
    }
}

} // namespace corrotti::dsp
