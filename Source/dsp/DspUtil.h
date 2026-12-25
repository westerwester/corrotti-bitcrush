// =============================================================================
//  CORROTTI BITCRUSH - DspUtil.h
//  Small realtime-safe helpers: RNG, smoothers, envelope, delay line.
// =============================================================================
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#if defined(__SSE__) || defined(_M_X64) || defined(_M_AMD64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1)
 #include <xmmintrin.h>
 #define CORROTTI_HAS_SSE 1
#else
 #define CORROTTI_HAS_SSE 0
#endif

namespace corrotti::dsp
{

constexpr double kPi    = 3.14159265358979323846;
constexpr double kTwoPi = 6.28318530717958647692;

inline float dbToGain (float db) noexcept   { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept    { return g > 1.0e-9f ? 20.0f * std::log10 (g) : -180.0f; }

inline bool isFiniteF (float v) noexcept    { return std::isfinite (v); }

/** Flush-to-zero / denormals-are-zero for the scope of a process call. */
class ScopedFlushDenormals
{
public:
    ScopedFlushDenormals() noexcept
    {
       #if CORROTTI_HAS_SSE
        old = _mm_getcsr();
        _mm_setcsr (old | 0x8040); // FTZ | DAZ
       #endif
    }
    ~ScopedFlushDenormals() noexcept
    {
       #if CORROTTI_HAS_SSE
        _mm_setcsr (old);
       #endif
    }
private:
    unsigned int old = 0;
};

/** SplitMix64 based generator: tiny state, good quality, allocation free. */
struct Rng
{
    uint64_t state = 0x9E3779B97F4A7C15ull;

    Rng() = default;
    explicit Rng (uint64_t seed) noexcept { setSeed (seed); }

    void setSeed (uint64_t seed) noexcept { state = seed != 0 ? seed : 0x9E3779B97F4A7C15ull; }

    uint64_t next64() noexcept
    {
        uint64_t z = (state += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    uint32_t next32() noexcept   { return (uint32_t) (next64() >> 32); }
    float    uni() noexcept      { return (float) (next32() >> 8) * (1.0f / 16777216.0f); } // [0,1)
    float    bi() noexcept       { return uni() * 2.0f - 1.0f; }                             // [-1,1)
    bool     chance (float p) noexcept { return uni() < p; }
    int      below (int n) noexcept    { return n <= 1 ? 0 : (int) (next32() % (uint32_t) n); }
    float    gauss() noexcept
    {
        // Irwin-Hall (4 uniforms) normalised to unit variance - cheap and bounded
        const float s = uni() + uni() + uni() + uni() - 2.0f;
        return s * 1.7320508f;
    }
};

/** Linear ramp smoother. */
struct LinearSmoother
{
    float current = 0.0f, target = 0.0f, step = 0.0f;
    int   remaining = 0, rampLength = 1;

    void setRampLength (double sampleRate, double seconds) noexcept
    {
        rampLength = std::max (1, (int) (sampleRate * seconds));
    }
    void setTarget (float t) noexcept
    {
        if (t == target) return;
        target = t;
        remaining = rampLength;
        step = (target - current) / (float) rampLength;
    }
    void snapTo (float v) noexcept { current = target = v; remaining = 0; step = 0.0f; }
    float next() noexcept
    {
        if (remaining > 0)
        {
            current += step;
            if (--remaining == 0) current = target;
        }
        return current;
    }
    float advance (int n) noexcept
    {
        if (remaining > 0)
        {
            if (n >= remaining) { current = target; remaining = 0; }
            else                { current += step * (float) n; remaining -= n; }
        }
        return current;
    }
    bool isSmoothing() const noexcept { return remaining > 0; }
};

/** One pole low-pass used for envelopes and slow parameter tracking. */
struct OnePole
{
    float a = 1.0f, z = 0.0f;
    void setTime (double sampleRate, double seconds) noexcept
    {
        a = seconds <= 0.0 ? 1.0f : (float) (1.0 - std::exp (-1.0 / (sampleRate * seconds)));
    }
    void setCutoff (double sampleRate, double hz) noexcept
    {
        a = (float) (1.0 - std::exp (-kTwoPi * hz / sampleRate));
    }
    float process (float x) noexcept { z += a * (x - z); return z; }
    void reset (float v = 0.0f) noexcept { z = v; }
};

/** Peak envelope follower with separate attack/release. */
struct EnvelopeFollower
{
    float att = 0.5f, rel = 0.001f, env = 0.0f;
    void prepare (double sr, double attackS, double releaseS) noexcept
    {
        att = (float) (1.0 - std::exp (-1.0 / (sr * attackS)));
        rel = (float) (1.0 - std::exp (-1.0 / (sr * releaseS)));
    }
    float process (float x) noexcept
    {
        const float a = std::abs (x);
        env += (a > env ? att : rel) * (a - env);
        return env;
    }
    void reset() noexcept { env = 0.0f; }
};

/** Power-of-two ring buffer delay line (allocation only in prepare). */
class DelayLine
{
public:
    void prepare (int maxDelaySamples)
    {
        int size = 1;
        while (size < maxDelaySamples + 4) size <<= 1;
        buffer.assign ((size_t) size, 0.0f);
        mask = size - 1;
        writePos = 0;
    }
    void reset() noexcept { std::fill (buffer.begin(), buffer.end(), 0.0f); writePos = 0; }

    void push (float x) noexcept
    {
        buffer[(size_t) writePos] = x;
        writePos = (writePos + 1) & mask;
    }
    /** delay >= 1 : 1 = most recent pushed sample */
    float read (int delay) const noexcept
    {
        return buffer[(size_t) ((writePos - delay) & mask)];
    }
    float readFrac (float delay) const noexcept
    {
        const int   i = (int) delay;
        const float f = delay - (float) i;
        const float a = read (i), b = read (i + 1);
        return a + f * (b - a);
    }
    int capacity() const noexcept { return mask + 1; }
    bool isPrepared() const noexcept { return ! buffer.empty(); }

private:
    std::vector<float> buffer;
    int mask = 0, writePos = 0;
};

inline float hermite (float xm1, float x0, float x1, float x2, float t) noexcept
{
    const float c0 = x0;
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * t + c2) * t + c1) * t + c0;
}

} // namespace corrotti::dsp
