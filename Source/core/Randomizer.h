// =============================================================================
//  CORROTTI BITCRUSH - Randomizer.h
//  "Musically interesting" randomisation used by the RANDOMIZE button.
//  Pure C++ (shared with the offline test-suite).
// =============================================================================
#pragma once

#include <cstdint>

namespace corrotti
{

/**
    Moves values[kNumParams] towards a curated random patch.
    amount 0..1: 0 = nothing changes, 1 = completely new patch.
    Only parameters flagged as 'randomizable' are touched (mix, output, auto gain,
    oversampling, clip guard and freeze are never randomised).
*/
void randomizeValues (float* values, float amount, uint64_t seed) noexcept;

} // namespace corrotti
