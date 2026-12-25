// =============================================================================
//  CORROTTI BITCRUSH - ParamMapping.h
//  Real parameter values (indexed by PID) -> EngineParams
// =============================================================================
#pragma once

#include "ParamSpecs.h"
#include "../dsp/EngineParams.h"

namespace corrotti
{

inline dsp::EngineParams makeEngineParams (const float* v) noexcept
{
    auto pct = [] (float x) { return x * 0.01f; };
    auto b   = [] (float x) { return x >= 0.5f; };
    auto i   = [] (float x) { return (int) (x + 0.5f); };

    dsp::EngineParams p;
    p.bits      = v[pBits];
    p.quantMode = i (v[pQMode]);
    p.bitSnap   = b (v[pBitSnap]);
    p.dither    = i (v[pDither]);
    p.rateHz    = v[pRate];
    p.dsMode    = i (v[pDsMode]);
    p.interp    = i (v[pInterp]);
    p.antiAlias = b (v[pAntiAlias]);
    p.jitter    = pct (v[pJitter]);

    p.driveDb   = v[pDrive];
    p.driveMode = i (v[pDriveMode]);

    p.preOn   = b (v[pPreOn]);   p.preType  = i (v[pPreType]);  p.preCut  = v[pPreCut];  p.preRes  = pct (v[pPreRes]);
    p.postOn  = b (v[pPostOn]);  p.postType = i (v[pPostType]); p.postCut = v[pPostCut]; p.postRes = pct (v[pPostRes]);

    p.feedback = pct (v[pFeedback]);
    p.fbTimeMs = v[pFbTime];

    p.stereoMode = i (v[pStereoMode]);
    p.link       = b (v[pLink]);
    p.width      = pct (v[pWidth]);
    p.offset     = pct (v[pOffset]);

    p.mix          = pct (v[pMix]);
    p.outputDb     = v[pOutput];
    p.autoGain     = b (v[pAutoGain]);
    p.guard        = b (v[pGuard]);
    p.oversampling = i (v[pOversampling]);

    for (int l = 0; l < 2; ++l)
    {
        const int base = l == 0 ? pL1Rate : pL2Rate;
        p.lfo[l].rateHz   = v[base + 0];
        p.lfo[l].sync     = b (v[base + 1]);
        p.lfo[l].division = i (v[base + 2]);
        p.lfo[l].wave     = i (v[base + 3]);
        p.lfo[l].depth    = pct (v[base + 4]);

        const int mbase = l == 0 ? pM1Bits : pM2Bits;
        for (int d = 0; d < kNumModDest; ++d)
            p.mod[l][d] = pct (v[mbase + d]);
    }

    p.gRandom   = pct (v[pGRandom]);
    p.gStutter  = pct (v[pGStutter]);
    p.gHold     = pct (v[pGHold]);
    p.gFlip     = pct (v[pGFlip]);
    p.gPitch    = pct (v[pGPitch]);
    p.gCorrupt  = pct (v[pGCorrupt]);
    p.gNoise    = pct (v[pGNoise]);
    p.gSync     = b (v[pGSync]);
    p.gDivision = i (v[pGDiv]);
    p.gTimeMs   = v[pGTime];
    p.freeze    = b (v[pFreeze]);
    p.freezeMs  = v[pFreezeLen];
    return p;
}

} // namespace corrotti
