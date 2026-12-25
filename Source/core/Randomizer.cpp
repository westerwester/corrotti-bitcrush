// =============================================================================
//  CORROTTI BITCRUSH - Randomizer.cpp
// =============================================================================
#include "Randomizer.h"
#include "ParamSpecs.h"
#include "../dsp/DspUtil.h"

#include <algorithm>
#include <cmath>

namespace corrotti
{
namespace
{
    using dsp::Rng;

    float logUniform (Rng& r, float lo, float hi) noexcept
    {
        return lo * std::pow (hi / lo, r.uni());
    }

    template <int N>
    int weighted (Rng& r, const float (&w)[N]) noexcept
    {
        float total = 0.0f;
        for (float x : w) total += x;
        float u = r.uni() * total;
        for (int i = 0; i < N; ++i)
        {
            if (u < w[i]) return i;
            u -= w[i];
        }
        return N - 1;
    }

    /** Builds a complete, coherent random patch. */
    void makeTarget (float* t, Rng& r) noexcept
    {
        // ------------------------------------------------------------ crush core
        {
            const float u = r.uni();
            if (u < 0.15f)      t[pBits] = 1.0f + 2.0f * r.uni();        // 1..3  brutal
            else if (u < 0.65f) t[pBits] = 3.0f + 5.0f * r.uni();        // 3..8  chiptune
            else                t[pBits] = 8.0f + 6.0f * r.uni();        // 8..14 texture
        }
        const float qw[] = { 40, 18, 10, 8, 12, 12 };
        t[pQMode]   = (float) weighted (r, qw);
        t[pBitSnap] = r.chance (0.3f) ? 1.0f : 0.0f;
        const float dw[] = { 60, 8, 14, 8, 10 };
        t[pDither]  = (float) weighted (r, dw);

        {
            const float u = r.uni();
            if (u < 0.12f)      t[pRate] = spec (pRate).maxValue;           // FULL
            else if (u < 0.27f) t[pRate] = logUniform (r, 300.0f, 2000.0f);  // destroyed
            else                t[pRate] = logUniform (r, 2000.0f, 30000.0f);
        }
        t[pDsMode]    = r.chance (0.35f) ? 1.0f : 0.0f;
        const float iw[] = { 60, 20, 20 };
        t[pInterp]    = (float) weighted (r, iw);
        t[pAntiAlias] = r.chance (0.4f) ? 1.0f : 0.0f;
        t[pJitter]    = r.chance (0.6f) ? 0.0f : 60.0f * r.uni();

        // ------------------------------------------------------------ drive
        const float mw[] = { 15, 25, 20, 20, 10, 10 };
        t[pDriveMode] = (float) weighted (r, mw);
        t[pDrive]     = (t[pDriveMode] >= 4.0f ? 12.0f : 24.0f) * r.uni();

        // ------------------------------------------------------------ filters
        t[pPreOn] = r.chance (0.3f) ? 1.0f : 0.0f;
        {
            const float fw[] = { 30, 60, 10 };
            const int ty = weighted (r, fw);
            t[pPreType] = (float) ty;
            t[pPreCut]  = ty == 0 ? logUniform (r, 2000.0f, 12000.0f)
                        : ty == 1 ? logUniform (r, 40.0f, 400.0f)
                                  : logUniform (r, 400.0f, 3000.0f);
            t[pPreRes]  = 40.0f * r.uni();
        }
        t[pPostOn] = r.chance (0.7f) ? 1.0f : 0.0f;
        {
            const float fw[] = { 75, 10, 15 };
            const int ty = weighted (r, fw);
            t[pPostType] = (float) ty;
            t[pPostCut]  = ty == 0 ? logUniform (r, 3000.0f, 16000.0f)
                         : ty == 1 ? logUniform (r, 100.0f, 600.0f)
                                   : logUniform (r, 800.0f, 4000.0f);
            t[pPostRes]  = 50.0f * r.uni();
        }

        // ------------------------------------------------------------ feedback
        t[pFeedback] = r.chance (0.7f) ? 0.0f : 10.0f + 50.0f * r.uni();
        t[pFbTime]   = logUniform (r, 5.0f, 300.0f);

        // ------------------------------------------------------------ stereo
        t[pStereoMode] = r.chance (0.25f) ? 1.0f : 0.0f;
        t[pLink]       = r.chance (0.75f) ? 1.0f : 0.0f;
        t[pWidth]      = 80.0f + 70.0f * r.uni();
        t[pOffset]     = r.chance (0.7f) ? 0.0f : 60.0f * r.uni();

        // ------------------------------------------------------------ LFOs + matrix
        const int musicalDivs[] = { 3, 5, 6, 8, 9, 12, 14 };   // 1/16 1/8T 1/8 1/4T 1/4 1/2 1/1
        for (int l = 0; l < 2; ++l)
        {
            const int b = l == 0 ? pL1Rate : pL2Rate;
            t[b + 0] = logUniform (r, 0.1f, 8.0f);
            t[b + 1] = r.chance (0.5f) ? 1.0f : 0.0f;
            t[b + 2] = (float) musicalDivs[r.below (7)];
            t[b + 3] = (float) r.below (5);
            t[b + 4] = 50.0f + 50.0f * r.uni();

            const int m = l == 0 ? pM1Bits : pM2Bits;
            for (int d = 0; d < kNumModDest; ++d)
                t[m + d] = r.chance (0.75f) ? 0.0f : (r.chance (0.5f) ? 1.0f : -1.0f) * (20.0f + 60.0f * r.uni());
        }

        // ------------------------------------------------------------ glitch
        auto amt = [&r] (float maxV) { return r.chance (0.65f) ? 0.0f : 5.0f + (maxV - 5.0f) * r.uni(); };
        t[pGRandom]  = amt (70.0f);
        t[pGStutter] = amt (70.0f);
        t[pGHold]    = amt (50.0f);
        t[pGFlip]    = amt (40.0f);
        t[pGPitch]   = amt (50.0f);
        t[pGCorrupt] = amt (40.0f);
        t[pGNoise]   = amt (40.0f);
        t[pGSync]    = r.chance (0.85f) ? 1.0f : 0.0f;
        const int gridDivs[] = { 3, 5, 6, 9 };                // 1/16 1/8T 1/8 1/4
        t[pGDiv]     = (float) gridDivs[r.below (4)];
        t[pGTime]    = logUniform (r, 60.0f, 400.0f);
        t[pFreezeLen] = logUniform (r, 60.0f, 600.0f);

        // never hand back a patch that is basically transparent
        const bool crushes = t[pBits] < 12.0f || t[pRate] < 24000.0f;
        if (! crushes)
            t[pBits] = 4.0f + 6.0f * r.uni();
    }
} // namespace

void randomizeValues (float* values, float amount, uint64_t seed) noexcept
{
    amount = std::clamp (amount, 0.0f, 1.0f);
    if (amount <= 0.0f)
        return;

    Rng r (seed);
    float target[kNumParams];
    for (int i = 0; i < kNumParams; ++i)
        target[i] = values[i];
    makeTarget (target, r);

    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& s = spec (i);
        if (! s.randomizable)
            continue;

        if (s.type == ParamType::Float)
        {
            // interpolate in the normalised (perceptual) domain
            const float a = toNormalised (i, values[i]);
            const float b = toNormalised (i, target[i]);
            values[i] = fromNormalised (i, a + amount * (b - a));
        }
        else if (r.uni() < amount)
        {
            values[i] = snapToLegal (i, target[i]);
        }
    }
}

} // namespace corrotti
