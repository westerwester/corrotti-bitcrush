// =============================================================================
//  CORROTTI BITCRUSH - ParamSpecs.h
//  Single source of truth for every parameter (IDs, ranges, defaults, units,
//  value <-> text conversion). Pure C++17: used by the JUCE plugin layer, the
//  preset system and the offline DSP test-suite.
// =============================================================================
#pragma once

#include <string>

namespace corrotti
{

enum class ParamType { Float, Choice, Bool };
enum class Scale     { Linear, Log, Skew };
enum class Unit      { None, Percent, Bits, Hz, Db, Ms, Bipolar };

struct ParamSpec
{
    const char* id;
    const char* name;
    ParamType   type;
    float       minValue;
    float       maxValue;
    float       defaultValue;
    Scale       scale;
    float       centre;          // only for Scale::Skew
    Unit        unit;
    const char* const* choices;  // only for ParamType::Choice
    int         numChoices;
    const char* tooltip;
    bool        inPresets;       // stored/recalled by presets
    bool        randomizable;    // touched by the RANDOMIZE button
};

// Parameter indices. ORDER MUST MATCH the table in ParamSpecs.cpp
enum PID : int
{
    // ---- crush core
    pBits = 0, pQMode, pBitSnap, pDither,
    pRate, pDsMode, pInterp, pAntiAlias, pJitter,
    // ---- drive
    pDrive, pDriveMode,
    // ---- filters
    pPreOn, pPreType, pPreCut, pPreRes,
    pPostOn, pPostType, pPostCut, pPostRes,
    // ---- feedback
    pFeedback, pFbTime,
    // ---- stereo
    pStereoMode, pLink, pWidth, pOffset,
    // ---- output
    pMix, pOutput, pAutoGain, pGuard, pOversampling,
    // ---- LFOs
    pL1Rate, pL1Sync, pL1Div, pL1Wave, pL1Depth,
    pL2Rate, pL2Sync, pL2Div, pL2Wave, pL2Depth,
    // ---- modulation matrix (LFO x destination)
    pM1Bits, pM1Rate, pM1Pre, pM1Post, pM1Drive, pM1Jitter,
    pM2Bits, pM2Rate, pM2Pre, pM2Post, pM2Drive, pM2Jitter,
    // ---- glitch
    pGRandom, pGStutter, pGHold, pGFlip, pGPitch, pGCorrupt, pGNoise,
    pGSync, pGDiv, pGTime, pRandAmount,
    pFreeze, pFreezeLen,

    kNumParams
};

enum ModDest : int { mdBits = 0, mdRate, mdPreCut, mdPostCut, mdDrive, mdJitter, kNumModDest };

const ParamSpec& spec (int index) noexcept;
int  indexOf (const std::string& id) noexcept;            // -1 if unknown

// real value <-> normalised [0..1]
float toNormalised   (int index, float value) noexcept;
float fromNormalised (int index, float norm) noexcept;
float snapToLegal    (int index, float value) noexcept;

// display
std::string formatValue (int index, float value, bool withUnit = true);
float       parseValue  (int index, const std::string& text) noexcept;

// tempo divisions shared by LFOs and glitch grid
int         numDivisions() noexcept;
const char* divisionName (int i) noexcept;
double      divisionBeats (int i) noexcept;   // length in quarter notes

// bit depths offered by the "Bit Snap" mode
int   numSnapBits() noexcept;
float snapBits (float bits) noexcept;

} // namespace corrotti
