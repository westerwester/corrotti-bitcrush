// =============================================================================
//  CORROTTI BITCRUSH - Oversampler.h
//  Cascaded linear-phase half-band FIR oversampler (2x / 4x / 8x).
//  Kaiser windowed, symmetric, zero taps skipped. Integer latency per setting
//  (47 / 53 / 55 base-rate samples); the engine pads every setting to the
//  same total latency so dry/wet stay perfectly aligned.
// =============================================================================
#pragma once

#include "DspUtil.h"

namespace corrotti::dsp
{

class HalfbandFIR
{
public:
    /** numTaps must be odd. Group delay = (numTaps - 1) / 2 samples. */
    void design (int numTaps, double kaiserBeta)
    {
        N = numTaps;
        D = (N - 1) / 2;
        taps.clear();

        std::vector<double> raw;
        double sum = 0.0;
        for (int k = 1; k <= D; k += 2)
        {
            const double ideal = std::sin (kPi * k * 0.5) / (kPi * k);
            const double r     = (double) k / (double) D;
            const double w     = besselI0 (kaiserBeta * std::sqrt (std::max (0.0, 1.0 - r * r))) / besselI0 (kaiserBeta);
            raw.push_back (ideal * w);
            sum += 2.0 * ideal * w;
        }
        // DC gain exactly 1: centre tap is 0.5, odd taps must sum to 0.5
        for (double v : raw)
            taps.push_back ((float) (v * 0.5 / sum));

        buffer.assign ((size_t) (2 * N), 0.0f);
        head = 0;
    }

    void reset() noexcept { std::fill (buffer.begin(), buffer.end(), 0.0f); head = 0; }

    inline void push (float x) noexcept
    {
        head = (head == 0 ? N - 1 : head - 1);
        buffer[(size_t) head]       = x;
        buffer[(size_t) (head + N)] = x;
    }

    inline float compute() const noexcept
    {
        const float* p = buffer.data() + head + D;
        float y = 0.5f * p[0];
        int k = 1;
        for (float h : taps)
        {
            y += h * (p[-k] + p[k]);
            k += 2;
        }
        return y;
    }

    int delay() const noexcept { return D; }

private:
    static double besselI0 (double x)
    {
        double sum = 1.0, term = 1.0;
        const double q = x * x * 0.25;
        for (int k = 1; k < 64; ++k)
        {
            term *= q / ((double) k * (double) k);
            sum += term;
            if (term < sum * 1.0e-17) break;
        }
        return sum;
    }

    std::vector<float> taps, buffer;
    int N = 1, D = 0, head = 0;
};

class Oversampler
{
public:
    static constexpr int kMaxStages = 3;
    static constexpr int kMaxFactor = 1 << kMaxStages;

    void prepare()
    {
        // stage 0 : 1x <-> 2x (steep), stage 1 : 2x <-> 4x, stage 2 : 4x <-> 8x
        const int    tapsPerStage[kMaxStages] = { 95, 25, 17 };
        const double beta[kMaxStages]         = { 9.2, 8.0, 7.5 };
        for (int s = 0; s < kMaxStages; ++s)
        {
            up[s].design (tapsPerStage[s], beta[s]);
            down[s].design (tapsPerStage[s], beta[s]);
        }
        reset();
    }

    void reset() noexcept
    {
        for (int s = 0; s < kMaxStages; ++s) { up[s].reset(); down[s].reset(); }
    }

    void setStages (int s) noexcept
    {
        s = std::clamp (s, 0, kMaxStages);
        if (s != stages) { stages = s; reset(); }
    }

    int getStages() const noexcept { return stages; }
    int factor() const noexcept    { return 1 << stages; }

    /** Latency (in base-rate samples) introduced by up + down sampling for a stage count. */
    static constexpr int latencyFor (int numStages) noexcept
    {
        return numStages <= 0 ? 0 : (numStages == 1 ? 47 : (numStages == 2 ? 53 : 55));
    }
    static constexpr int kMaxLatency = 55;

    /** One base-rate sample in -> factor() samples out. */
    inline void upsample (float x, float* out) noexcept
    {
        float a[kMaxFactor], b[kMaxFactor];
        a[0] = x;
        int n = 1;
        for (int s = 0; s < stages; ++s)
        {
            for (int i = 0; i < n; ++i)
            {
                up[s].push (a[i] * 2.0f);
                b[2 * i] = up[s].compute();
                up[s].push (0.0f);
                b[2 * i + 1] = up[s].compute();
            }
            n *= 2;
            std::memcpy (a, b, sizeof (float) * (size_t) n);
        }
        std::memcpy (out, a, sizeof (float) * (size_t) n);
    }

    /** factor() samples in -> one base-rate sample out. */
    inline float downsample (const float* in) noexcept
    {
        float a[kMaxFactor];
        int n = factor();
        std::memcpy (a, in, sizeof (float) * (size_t) n);
        for (int s = stages - 1; s >= 0; --s)
        {
            for (int i = 0; i < n / 2; ++i)
            {
                down[s].push (a[2 * i]);
                const float y = down[s].compute();
                down[s].push (a[2 * i + 1]);
                a[i] = y;
            }
            n /= 2;
        }
        return a[0];
    }

private:
    HalfbandFIR up[kMaxStages], down[kMaxStages];
    int stages = 0;
};

} // namespace corrotti::dsp
