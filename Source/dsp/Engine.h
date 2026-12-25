// =============================================================================
//  CORROTTI BITCRUSH - Engine.h
//  The complete realtime engine. Framework independent (no JUCE), allocation
//  free after prepare(), lock free metering for the GUI.
//
//  Signal flow (per channel, wet path):
//   in -> [M/S enc] -> PRE FILTER -> +feedback -> ( OVERSAMPLED: DRIVE ->
//   SAMPLE-RATE REDUCER (jitter, AA, interpolation) -> +LFSR noise ->
//   QUANTIZER (dither / noise shaping / bit flip) ) -> latency pad ->
//   DC-error remover -> GLITCH -> FREEZE -> [M/S dec] -> POST FILTER ->
//   WIDTH -> (feedback tap) -> AUTO GAIN -> declick -> MIX with latency
//   aligned dry -> OUTPUT -> CLIP GUARD
// =============================================================================
#pragma once

#include <array>
#include <atomic>

#include "DspUtil.h"
#include "EngineParams.h"
#include "Filters.h"
#include "Glitch.h"
#include "Lfo.h"
#include "Oversampler.h"
#include "Quantizer.h"
#include "Saturator.h"

namespace corrotti::dsp
{

/** Lock-free data published by the audio thread for the GUI. */
struct MeterData
{
    static constexpr int kScopeSize = 8192;   // power of two

    std::atomic<float> inPeak[2]  { { 0.0f }, { 0.0f } };
    std::atomic<float> outPeak[2] { { 0.0f }, { 0.0f } };
    std::atomic<float> processLevel { 0.0f };   // 0..1 amount of change introduced by the crush core
    std::atomic<float> effectiveRate { 44100.0f };
    std::atomic<float> effectiveBits { 32.0f };
    std::atomic<float> hostRate { 44100.0f };
    std::atomic<float> autoGainDb { 0.0f };
    std::atomic<int>   glitchType { 0 };
    std::atomic<int>   freezeActive { 0 };
    std::atomic<float> lfoValue[2] { { 0.0f }, { 0.0f } };
    std::atomic<int>   scopeWrite { 0 };
    std::array<std::atomic<float>, kScopeSize> scopeOut {};
    std::array<std::atomic<float>, kScopeSize> scopeIn {};

    /** GUI side: read & reset a peak */
    static float takePeak (std::atomic<float>& a) noexcept { return a.exchange (0.0f, std::memory_order_acq_rel); }
};

class Engine
{
public:
    static constexpr int kLatency = Oversampler::kMaxLatency;   // constant for every oversampling setting
    static constexpr int kControlInterval = 16;

    Engine();

    /** Allocates everything. Call from a non-realtime thread. */
    void prepare (double sampleRate, int maxBlockSize);
    /** Clears all state (no allocation). */
    void reset() noexcept;

    /** Copy of the parameters for the next block (audio thread). */
    void setParameters (const EngineParams& p) noexcept;

    /** Processes in place. numChannels: 1 or 2. */
    void process (float* const* channels, int numChannels, int numSamples, const Transport& t) noexcept;

    /** Latency compensated pass-through for host bypass. */
    void processBypassed (float* const* channels, int numChannels, int numSamples) noexcept;

    /** Fades the wet path in again (used after preset changes / discrete switches). */
    void triggerDeclick() noexcept { declickPending = true; }

    int getLatencySamples() const noexcept { return kLatency; }
    MeterData& getMeters() noexcept { return meters; }

private:
    struct Clock
    {
        double phase = 0.0, inc = 0.0, mult = 1.0;
        float  drift = 0.0f;
        int    counter = 0, periodN = 1;
        Rng    rng;
    };

    struct ReducerChannel
    {
        float  held[4] { 0, 0, 0, 0 };
        float  xPrev = 0.0f;
        double lpPrev = 0.0;
        bool   captured = false;
    };

    void controlUpdate() noexcept;
    void advanceClocks (int numChannels) noexcept;
    float reduce (int ch, float v, int numChannels) noexcept;
    void newPeriod (Clock& c, float jitterAmount) noexcept;
    void handleTransportAtBlockStart (const Transport& t) noexcept;
    void tickGlitch (int numChannels) noexcept;
    float guardClip (float x) const noexcept;
    void resetStatesAfterFault() noexcept;

    // ----------------------------------------------------------------- config
    double fs = 44100.0, fsOS = 88200.0;
    int    osStages = 1;
    bool   prepared = false;

    EngineParams params, prevParams;
    bool firstParams = true;
    Transport transport;

    // ----------------------------------------------------------------- smoothers
    LinearSmoother bitsSm, rateLogSm, preCutLogSm, postCutLogSm, preResSm, postResSm, jitterSm, noiseSm,
                   flipSm, driveDbSm;                                              // control rate
    LinearSmoother mixSm, outGainSm, widthSm, fbAmtSm, fbTimeSm, preOnSm, postOnSm,
                   reducerMixSm, aaMixSm;                                          // audio rate
    LinearSmoother driveGainSm[2];

    // ----------------------------------------------------------------- delays
    DelayLine dryDelay[2], refDelay[2], padDelay[2], fbDelay[2];

    // ----------------------------------------------------------------- core
    Oversampler    os[2];
    Clock          clocks[2];
    ReducerChannel red[2];
    SvfCoeffs      aaC1, aaC2;
    SvfState       aaS1[2], aaS2[2];
    QuantConfig    qc[2];
    QuantChannelState qs[2];
    Rng            qRng[2], flipRng;
    uint32_t       lfsr[2] { 0x7FFFu, 0x5A5Au };
    float          noiseVal[2] { 0, 0 };
    float          noiseLevel = 0.0f, flipProbPerOsSample = 0.0f;
    EnvelopeFollower inEnv[2];
    float          rateEff[2] { 44100.0f, 44100.0f };
    float          jitterEff[2] { 0, 0 };
    float          offsetPhase = 0.0f;

    // ----------------------------------------------------------------- filters
    SvfCoeffs preC[2], postC[2];
    SvfState  preS[2], postS[2];
    int       preType = 1, postType = 0;

    // ----------------------------------------------------------------- post-core
    OnePole   dcErr[2];
    DcBlocker fbDc[2];
    float     fbEnv[2] { 0, 0 };
    float     fbEnvRelease = 0.999f;
    GlitchEngine glitch;
    Freezer   freezer[2];

    // ----------------------------------------------------------------- modulation
    Lfo   lfo[2];
    float lfoOut[2][2] {};      // [lfo][channel]
    float modSum[2][6] {};      // [channel][dest]

    // ----------------------------------------------------------------- glitch grid
    double tickPos = 0.0, tickInc = 0.0;
    long long lastTick = -1;
    int    tickLength = 4096;
    float  jumpBits = 0.0f, jumpRateMul = 1.0f;

    // ----------------------------------------------------------------- output stage
    OnePole dryPow, wetPow;
    float   autoGain = 1.0f, autoGainTarget = 1.0f, autoGainCoeff = 0.001f;
    bool    declickPending = false;
    float   declickHold[2] { 0, 0 }, declickEnv = 0.0f, declickDecay = 0.99f, fadeIn = 1.0f, fadeInStep = 0.01f;
    float   lastWet[2] { 0, 0 };

    // ----------------------------------------------------------------- metering
    int     ctrlCounter = 0;
    float   errAcc = 0.0f, refAcc = 0.0f;
    OnePole errPowM, refPowM;
    MeterData meters;
    bool    faultDetected = false;
};

} // namespace corrotti::dsp
