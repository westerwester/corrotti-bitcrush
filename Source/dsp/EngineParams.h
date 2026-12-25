// =============================================================================
//  CORROTTI BITCRUSH - EngineParams.h
//  Plain parameter snapshot handed to the engine once per block.
// =============================================================================
#pragma once

namespace corrotti::dsp
{

struct LfoParams
{
    float rateHz = 1.0f;
    bool  sync   = false;
    int   division = 9;
    int   wave   = 0;
    float depth  = 1.0f;     // 0..1
};

struct EngineParams
{
    // crush core
    float bits = 32.0f;  int quantMode = 0;  bool bitSnap = false;  int dither = 0;
    float rateHz = 192000.0f; int dsMode = 0; int interp = 0; bool antiAlias = false;
    float jitter = 0.0f;                     // 0..1
    // drive
    float driveDb = 0.0f; int driveMode = 0;
    // filters
    bool  preOn = false;  int preType = 1;  float preCut = 120.0f;   float preRes = 0.1f;
    bool  postOn = false; int postType = 0; float postCut = 12000.0f; float postRes = 0.1f;
    // feedback
    float feedback = 0.0f; float fbTimeMs = 40.0f;
    // stereo
    int   stereoMode = 0; bool link = true; float width = 1.0f; float offset = 0.0f;
    // output
    float mix = 1.0f; float outputDb = 0.0f; bool autoGain = false; bool guard = true; int oversampling = 1;
    // modulation
    LfoParams lfo[2];
    float mod[2][6] = { { 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0 } };   // -1..1
    // glitch
    float gRandom = 0.0f, gStutter = 0.0f, gHold = 0.0f, gFlip = 0.0f, gPitch = 0.0f, gCorrupt = 0.0f, gNoise = 0.0f;
    bool  gSync = true; int gDivision = 3; float gTimeMs = 125.0f;
    bool  freeze = false; float freezeMs = 250.0f;
};

struct Transport
{
    bool   isPlaying = false;
    bool   hasPpq = false;
    double bpm = 120.0;
    double ppq = 0.0;
};

} // namespace corrotti::dsp
