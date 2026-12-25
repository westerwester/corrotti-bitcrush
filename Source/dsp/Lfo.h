// =============================================================================
//  CORROTTI BITCRUSH - Lfo.h
// =============================================================================
#pragma once

#include "DspUtil.h"

namespace corrotti::dsp
{

enum LfoWave { lwSine = 0, lwTriangle, lwSquare, lwSaw, lwRandom, kNumLfoWaves };

class Lfo
{
public:
    void reset (uint64_t seed) noexcept
    {
        phase = 0.0;
        rng.setSeed (seed);
        randPrev = 0.0f;
        randCur = rng.bi();
    }

    void setPhase (double p) noexcept
    {
        p -= std::floor (p);
        if (p < phase - 0.5) newRandom();   // wrapped forward through a cycle boundary
        phase = p;
    }

    void advance (double inc) noexcept
    {
        phase += inc;
        if (phase >= 1.0)
        {
            phase -= std::floor (phase);
            newRandom();
        }
    }

    double getPhase() const noexcept { return phase; }

    /** value in [-1, 1] for the current phase plus an extra offset (in cycles) */
    float value (int wave, double phaseOffset = 0.0) const noexcept
    {
        double p = phase + phaseOffset;
        p -= std::floor (p);
        switch (wave)
        {
            case lwTriangle:
                return (float) (p < 0.25 ? 4.0 * p : (p < 0.75 ? 2.0 - 4.0 * p : 4.0 * p - 4.0));
            case lwSquare:   return p < 0.5 ? 1.0f : -1.0f;
            case lwSaw:      return (float) (2.0 * p - 1.0);
            case lwRandom:   return randCur;
            case lwSine:
            default:         return (float) std::sin (kTwoPi * p);
        }
    }

private:
    void newRandom() noexcept { randPrev = randCur; randCur = rng.bi(); }

    double phase = 0.0;
    Rng rng;
    float randPrev = 0.0f, randCur = 0.0f;
};

} // namespace corrotti::dsp
