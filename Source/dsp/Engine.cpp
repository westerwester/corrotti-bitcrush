// =============================================================================
//  CORROTTI BITCRUSH - Engine.cpp
// =============================================================================
#include "Engine.h"
#include "../core/ParamSpecs.h"

namespace corrotti::dsp
{

Engine::Engine()
{
    for (auto& a : meters.scopeOut) a.store (0.0f, std::memory_order_relaxed);
    for (auto& a : meters.scopeIn)  a.store (0.0f, std::memory_order_relaxed);
}

void Engine::prepare (double sampleRate, int /*maxBlockSize*/)
{
    fs = sampleRate > 0.0 ? sampleRate : 44100.0;
    fsOS = fs * (double) (1 << osStages);

    for (int c = 0; c < 2; ++c)
    {
        dryDelay[c].prepare (kLatency + 8);
        refDelay[c].prepare (kLatency + 8);
        padDelay[c].prepare (kLatency + 8);
        fbDelay[c].prepare ((int) (fs * 0.52) + 8);
        os[c].prepare();
        os[c].setStages (osStages);
        inEnv[c].prepare (fs, 0.001, 0.08);
        freezer[c].prepare (fs);
        dcErr[c].setCutoff (fs, 5.0);
        fbDc[c].prepare (fs, 12.0);
        driveGainSm[c].rampLength = kControlInterval;
    }
    glitch.prepare (fs);

    // control-rate smoothers (lengths in samples, advanced kControlInterval at a time)
    bitsSm.setRampLength (fs, 0.025);
    rateLogSm.setRampLength (fs, 0.03);
    preCutLogSm.setRampLength (fs, 0.03);
    postCutLogSm.setRampLength (fs, 0.03);
    preResSm.setRampLength (fs, 0.03);
    postResSm.setRampLength (fs, 0.03);
    jitterSm.setRampLength (fs, 0.03);
    noiseSm.setRampLength (fs, 0.05);
    flipSm.setRampLength (fs, 0.05);
    driveDbSm.setRampLength (fs, 0.02);
    // audio-rate smoothers
    mixSm.setRampLength (fs, 0.02);
    outGainSm.setRampLength (fs, 0.02);
    widthSm.setRampLength (fs, 0.03);
    fbAmtSm.setRampLength (fs, 0.03);
    fbTimeSm.setRampLength (fs, 0.12);
    preOnSm.setRampLength (fs, 0.008);
    postOnSm.setRampLength (fs, 0.008);
    reducerMixSm.setRampLength (fs, 0.01);
    aaMixSm.setRampLength (fs, 0.02);

    dryPow.setTime (fs, 0.4);
    wetPow.setTime (fs, 0.4);
    autoGainCoeff = (float) (1.0 - std::exp (-1.0 / (fs * 0.25)));
    errPowM.setTime (fs / kControlInterval, 0.15);
    refPowM.setTime (fs / kControlInterval, 0.15);
    declickDecay = (float) std::exp (-1.0 / (0.003 * fs));
    fadeInStep   = (float) (1.0 / (0.012 * fs));
    fbEnvRelease = (float) std::exp (-1.0 / (0.15 * fs));

    meters.hostRate.store ((float) fs);
    prepared = true;
    reset();
}

void Engine::reset() noexcept
{
    for (int c = 0; c < 2; ++c)
    {
        dryDelay[c].reset(); refDelay[c].reset(); padDelay[c].reset(); fbDelay[c].reset();
        os[c].reset();
        clocks[c] = Clock();
        clocks[c].rng.setSeed (0xC10C4ull + (uint64_t) c * 977ull);
        red[c] = ReducerChannel();
        aaS1[c].reset(); aaS2[c].reset();
        qs[c].reset();
        qRng[c].setSeed (0xD17E5ull + (uint64_t) c * 31337ull);
        noiseVal[c] = 0.0f;
        inEnv[c].reset();
        preS[c].reset(); postS[c].reset();
        dcErr[c].reset();
        fbDc[c].reset();
        fbEnv[c] = 0.0f;
        freezer[c].reset();
        declickHold[c] = 0.0f;
        lastWet[c] = 0.0f;
    }
    lfsr[0] = 0x7FFFu; lfsr[1] = 0x5A5Au;
    flipRng.setSeed (0xF11Bull);
    glitch.reset();
    lfo[0].reset (0x1F01ull);
    lfo[1].reset (0x1F02ull);
    tickPos = 0.0; lastTick = -1;
    jumpBits = 0.0f; jumpRateMul = 1.0f;
    autoGain = 1.0f; autoGainTarget = 1.0f;
    dryPow.reset(); wetPow.reset(); errPowM.reset(); refPowM.reset();
    declickEnv = 0.0f; fadeIn = 1.0f; declickPending = false;
    errAcc = refAcc = 0.0f;
    ctrlCounter = 0;
    firstParams = true;
    faultDetected = false;
}

void Engine::setParameters (const EngineParams& p) noexcept
{
    if (! firstParams)
    {
        if (p.quantMode != params.quantMode || p.dsMode != params.dsMode || p.interp != params.interp
            || p.driveMode != params.driveMode || p.preType != params.preType || p.postType != params.postType
            || p.stereoMode != params.stereoMode || p.bitSnap != params.bitSnap || p.oversampling != params.oversampling
            || p.link != params.link)
            declickPending = true;
    }
    params = p;

    const int wantedStages = std::clamp (p.oversampling, 0, Oversampler::kMaxStages);
    if (wantedStages != osStages)
    {
        osStages = wantedStages;
        fsOS = fs * (double) (1 << osStages);
        for (auto& o : os) o.setStages (osStages);
        for (auto& r : red) r = ReducerChannel();
        for (int c = 0; c < 2; ++c) { aaS1[c].reset(); aaS2[c].reset(); }
    }

    bitsSm.setTarget (p.bits);
    rateLogSm.setTarget (std::log2 (std::max (20.0f, p.rateHz)));
    preCutLogSm.setTarget (std::log2 (std::max (20.0f, p.preCut)));
    postCutLogSm.setTarget (std::log2 (std::max (20.0f, p.postCut)));
    preResSm.setTarget (p.preRes);
    postResSm.setTarget (p.postRes);
    jitterSm.setTarget (p.jitter);
    noiseSm.setTarget (p.gNoise);
    flipSm.setTarget (p.gFlip);
    driveDbSm.setTarget (p.driveDb);
    mixSm.setTarget (std::clamp (p.mix, 0.0f, 1.0f));
    outGainSm.setTarget (dbToGain (p.outputDb));
    widthSm.setTarget (p.width);
    fbAmtSm.setTarget (std::clamp (p.feedback, 0.0f, 0.95f));
    fbTimeSm.setTarget (p.fbTimeMs);
    preOnSm.setTarget (p.preOn ? 1.0f : 0.0f);
    postOnSm.setTarget (p.postOn ? 1.0f : 0.0f);

    if (firstParams)
    {
        for (auto* s : { &bitsSm, &rateLogSm, &preCutLogSm, &postCutLogSm, &preResSm, &postResSm, &jitterSm,
                         &noiseSm, &flipSm, &driveDbSm, &mixSm, &outGainSm, &widthSm, &fbAmtSm, &fbTimeSm,
                         &preOnSm, &postOnSm })
            s->snapTo (s->target);
        const bool active = p.rateHz < (float) fs * 0.999f || p.jitter > 0.001f;
        reducerMixSm.snapTo (active ? 1.0f : 0.0f);
        aaMixSm.snapTo ((p.antiAlias && active) ? 1.0f : 0.0f);
        for (auto& d : driveGainSm) d.snapTo (dbToGain (p.driveDb));
        firstParams = false;
        ctrlCounter = 0;
    }
}

// =============================================================================
void Engine::newPeriod (Clock& c, float jitterAmount) noexcept
{
    c.drift += (c.rng.bi() * 0.5f - c.drift) * 0.1f;
    if (jitterAmount <= 0.0f)
        c.mult = 1.0;
    else
        c.mult = std::clamp (1.0 + (double) jitterAmount * (0.8 * (double) c.rng.bi() + 1.5 * (double) c.drift), 0.2, 4.0);
}

void Engine::advanceClocks (int numChannels) noexcept
{
    const bool linked = params.link || numChannels < 2;
    const int nClocks = linked ? 1 : 2;
    for (int k = 0; k < nClocks; ++k)
    {
        Clock& ck = clocks[k];
        if (params.dsMode == 1)
        {
            if (++ck.counter >= ck.periodN)
            {
                ck.counter = 0;
                newPeriod (ck, jitterEff[k]);
                ck.periodN = std::max (1, (int) std::lround (fsOS / (double) rateEff[k] * ck.mult));
            }
            ck.phase = (double) ck.counter / (double) ck.periodN;
        }
        else
        {
            ck.phase += ck.inc / ck.mult;
            if (ck.phase >= 1.0)
            {
                ck.phase -= std::floor (ck.phase);
                newPeriod (ck, jitterEff[k]);
            }
        }
    }
}

float Engine::reduce (int c, float v, int numChannels) noexcept
{
    const bool linked = params.link || numChannels < 2;
    const Clock& ck = clocks[linked ? 0 : c];
    ReducerChannel& rc = red[c];
    const double off = (c == 1) ? (double) params.offset : 0.0;

    double lp;
    bool wrapped;
    if (params.dsMode == 1)
    {
        const int offN = (int) std::lround (off * ck.periodN);
        const int idx  = (ck.counter + offN) % std::max (1, ck.periodN);
        wrapped = (idx == 0);
        lp = (double) idx / (double) std::max (1, ck.periodN);
    }
    else
    {
        lp = ck.phase + off;
        lp -= std::floor (lp);
        wrapped = lp < rc.lpPrev;
    }

    rc.captured = false;
    if (wrapped)
    {
        float cap = v;
        if (params.dsMode == 0)
        {
            const double incEff = ck.inc / ck.mult;
            const auto frac = (float) std::clamp (incEff > 0.0 ? lp / incEff : 0.0, 0.0, 1.0);
            cap = v - frac * (v - rc.xPrev);
        }
        rc.held[3] = rc.held[2];
        rc.held[2] = rc.held[1];
        rc.held[1] = rc.held[0];
        rc.held[0] = cap;
        rc.captured = true;
    }
    rc.xPrev  = v;
    rc.lpPrev = lp;

    const auto t = (float) lp;
    switch (params.interp)
    {
        case 1:  return rc.held[1] + (rc.held[0] - rc.held[1]) * t;
        case 2:  return hermite (rc.held[3], rc.held[2], rc.held[1], rc.held[0], t);
        default: return rc.held[0];
    }
}

// =============================================================================
void Engine::controlUpdate() noexcept
{
    const int n = kControlInterval;
    const float bits     = bitsSm.advance (n);
    const float rateLog  = rateLogSm.advance (n);
    const float preLog   = preCutLogSm.advance (n);
    const float postLog  = postCutLogSm.advance (n);
    const float preRes   = preResSm.advance (n);
    const float postRes  = postResSm.advance (n);
    const float jitter   = jitterSm.advance (n);
    const float noise    = noiseSm.advance (n);
    const float flip     = flipSm.advance (n);
    const float driveDb  = driveDbSm.advance (n);

    // ---------------------------------------------------------------- LFOs
    offsetPhase = params.offset * 0.5f;
    const double bpm = transport.bpm > 1.0 ? transport.bpm : 120.0;
    for (int l = 0; l < 2; ++l)
    {
        const auto& lp = params.lfo[l];
        const double inc = lp.sync ? (double) n / (divisionBeats (lp.division) * 60.0 / bpm * fs)
                                   : (double) lp.rateHz * (double) n / fs;
        for (int c = 0; c < 2; ++c)
            lfoOut[l][c] = lfo[l].value (lp.wave, c == 1 ? (double) offsetPhase : 0.0) * lp.depth;
        lfo[l].advance (inc);
        meters.lfoValue[l].store (lfoOut[l][0], std::memory_order_relaxed);
    }
    for (int c = 0; c < 2; ++c)
        for (int d = 0; d < 6; ++d)
            modSum[c][d] = lfoOut[0][c] * params.mod[0][d] + lfoOut[1][c] * params.mod[1][d];

    // ---------------------------------------------------------------- glitch crush jump
    float jb = 0.0f, jr = 1.0f;
    if (! glitch.ch[0].crushJump (jb, jr)) { jb = 0.0f; jr = 1.0f; }
    jumpBits = jb; jumpRateMul = jr;

    // ---------------------------------------------------------------- per channel
    const auto host = (float) fs;
    bool anyActive = false;
    const double preQ  = resonanceToQ (preRes);
    const double postQ = resonanceToQ (postRes);

    for (int c = 0; c < 2; ++c)
    {
        float b = std::clamp (bits + modSum[c][mdBits] * 12.0f - jumpBits, 1.0f, 32.0f);
        if (params.bitSnap) b = snapBits (b);
        qc[c].set (b, params.quantMode, params.dither);

        float r = std::exp2 (rateLog + modSum[c][mdRate] * 5.0f) * jumpRateMul;
        r = std::clamp (r, 20.0f, 192000.0f);
        const float j = std::clamp (jitter + modSum[c][mdJitter], 0.0f, 1.0f);
        const bool active = r < host * 0.999f || j > 0.001f;
        anyActive = anyActive || active;
        rateEff[c]   = std::min (r, host);
        jitterEff[c] = j;
        clocks[c].inc = std::clamp ((double) rateEff[c] / fsOS, 1.0e-7, 1.0);

        const float dDb = std::clamp (driveDb + modSum[c][mdDrive] * 24.0f, 0.0f, 48.0f);
        driveGainSm[c].setTarget (dbToGain (dDb));

        const float pc = std::clamp (std::exp2 (preLog + modSum[c][mdPreCut] * 5.0f), 20.0f, 20000.0f);
        const float qc2 = std::clamp (std::exp2 (postLog + modSum[c][mdPostCut] * 5.0f), 20.0f, 20000.0f);
        preC[c].set (pc, preQ, fs);
        postC[c].set (qc2, postQ, fs);
    }

    reducerMixSm.setTarget (anyActive ? 1.0f : 0.0f);
    const float aaCut = 0.45f * std::min (rateEff[0], rateEff[1]);
    aaC1.set (aaCut, 0.5412, fsOS);
    aaC2.set (aaCut, 1.3066, fsOS);
    aaMixSm.setTarget ((params.antiAlias && anyActive) ? 1.0f : 0.0f);

    noiseLevel = noise * 0.6f;
    flipProbPerOsSample = flip * flip * 0.008f / (float) (1 << osStages);

    // ---------------------------------------------------------------- metering / auto gain
    errPowM.process (errAcc / (float) n);
    refPowM.process (refAcc / (float) n);
    errAcc = refAcc = 0.0f;

    if (params.autoGain)
    {
        const float d = dryPow.z, w = wetPow.z;
        if (d > 1.0e-7f && w > 1.0e-10f)
            autoGainTarget = std::clamp (std::sqrt (d / w), 0.125f, 4.0f);
    }
    else
    {
        autoGainTarget = 1.0f;
    }

    const bool reducing = reducerMixSm.target > 0.5f;
    meters.effectiveRate.store (reducing ? rateEff[0] : host, std::memory_order_relaxed);
    meters.effectiveBits.store (qc[0].active ? qc[0].bits : 32.0f, std::memory_order_relaxed);
}

void Engine::handleTransportAtBlockStart (const Transport& t) noexcept
{
    transport = t;
    const double bpm = (t.bpm > 1.0 && t.bpm < 2000.0) ? t.bpm : 120.0;
    transport.bpm = bpm;

    const double divBeats = divisionBeats (params.gDivision);
    if (params.gSync)
        tickLength = std::max (16, (int) (divBeats * 60.0 / bpm * fs));
    else
        tickLength = std::max (16, (int) (params.gTimeMs * 0.001 * fs));
    tickInc = 1.0 / (double) tickLength;

    if (params.gSync && t.isPlaying && t.hasPpq)
        tickPos = t.ppq / divBeats - tickInc;

    for (int l = 0; l < 2; ++l)
        if (params.lfo[l].sync && t.isPlaying && t.hasPpq)
            lfo[l].setPhase (t.ppq / divisionBeats (params.lfo[l].division));
}

float Engine::guardClip (float x) const noexcept
{
    constexpr float k = 0.891f;   // -1 dBFS: everything below is untouched
    const float a = std::abs (x);
    if (a <= k) return x;
    const float y = k + (1.0f - k) * std::tanh ((a - k) / (1.0f - k));
    return x < 0.0f ? -y : y;
}

void Engine::resetStatesAfterFault() noexcept
{
    for (int c = 0; c < 2; ++c)
    {
        refDelay[c].reset(); padDelay[c].reset(); fbDelay[c].reset();
        os[c].reset();
        red[c] = ReducerChannel();
        aaS1[c].reset(); aaS2[c].reset();
        qs[c].reset();
        preS[c].reset(); postS[c].reset();
        dcErr[c].reset(); fbDc[c].reset(); fbEnv[c] = 0.0f;
        freezer[c].reset();
        lastWet[c] = declickHold[c] = 0.0f;
    }
    glitch.reset();
    autoGain = 1.0f;
    dryPow.reset(); wetPow.reset();
    declickEnv = 0.0f; fadeIn = 0.0f;
}

// =============================================================================
void Engine::processBypassed (float* const* io, int numChannels, int numSamples) noexcept
{
    if (! prepared) return;
    numChannels = std::clamp (numChannels, 1, 2);
    for (int c = 0; c < numChannels; ++c)
    {
        float* d = io[c];
        for (int n = 0; n < numSamples; ++n)
        {
            dryDelay[c].push (d[n]);
            d[n] = dryDelay[c].read (kLatency + 1);
        }
    }
    declickPending = true;   // wet path is stale when we come back
}

void Engine::process (float* const* io, int numChannels, int numSamples, const Transport& t) noexcept
{
    if (! prepared || numSamples <= 0 || io == nullptr) return;
    ScopedFlushDenormals ftz;

    const int nch = std::clamp (numChannels, 1, 2);
    handleTransportAtBlockStart (t);

    if (declickPending)
    {
        declickPending = false;
        for (int c = 0; c < 2; ++c) declickHold[c] = lastWet[c];
        declickEnv = 1.0f;
        fadeIn = 0.0f;
    }

    const int  F       = 1 << osStages;
    const int  pad     = kLatency - Oversampler::latencyFor (osStages);
    const bool ms      = params.stereoMode == 1 && nch == 2;
    const bool linked  = params.link || nch < 2;
    const bool freezeOn = params.freeze;
    const int  freezeLen = (int) (params.freezeMs * 0.001 * fs);
    const GlitchSettings gs { params.gRandom, params.gStutter, params.gHold, params.gPitch, params.gCorrupt, params.link };

    float inPk[2] { 0, 0 }, outPk[2] { 0, 0 };
    int sw = meters.scopeWrite.load (std::memory_order_relaxed);
    constexpr int scopeMask = MeterData::kScopeSize - 1;

    for (int n = 0; n < numSamples; ++n)
    {
        if (ctrlCounter <= 0)
        {
            controlUpdate();
            ctrlCounter = kControlInterval;
        }
        --ctrlCounter;

        // ------------------------------------------------------------ glitch grid
        tickPos += tickInc;
        {
            const auto tk = (long long) std::floor (tickPos);
            if (tk != lastTick)
            {
                lastTick = tk;
                glitch.tick (tickLength, gs, nch);
            }
        }

        // ------------------------------------------------------------ input / dry
        float x[2] { io[0][n], nch > 1 ? io[1][n] : 0.0f };
        float dry[2] { 0, 0 }, a[2] { 0, 0 };
        for (int c = 0; c < nch; ++c)
        {
            dryDelay[c].push (x[c]);
            dry[c] = dryDelay[c].read (kLatency + 1);
            inPk[c] = std::max (inPk[c], std::abs (x[c]));
        }

        if (ms) { a[0] = (x[0] + x[1]) * 0.5f; a[1] = (x[0] - x[1]) * 0.5f; }
        else    { a[0] = x[0]; a[1] = x[1]; }

        // ------------------------------------------------------------ pre filter
        const float preMix = preOnSm.next();
        if (preMix > 0.0f)
            for (int c = 0; c < nch; ++c)
            {
                const float f = preS[c].process (a[c], preC[c], params.preType);
                a[c] += preMix * (f - a[c]);
            }

        // ------------------------------------------------------------ feedback injection
        const float fbAmt = fbAmtSm.next();
        const float fbT   = fbTimeSm.next();
        if (fbAmt > 1.0e-4f)
        {
            const float dS = std::clamp (fbT * 0.001f * (float) fs, 1.0f, (float) (fbDelay[0].capacity() - 4));
            for (int c = 0; c < nch; ++c)
            {
                float v = fbDc[c].process (fbDelay[c].readFrac (dS));
                const float av = std::abs (v);
                fbEnv[c] = av > fbEnv[c] ? av : fbEnv[c] * fbEnvRelease;
                const float g = fbEnv[c] > 0.7f ? 0.7f / fbEnv[c] : 1.0f;   // loop AGC: never runs away
                v = std::tanh (v * g * 1.2f) * 0.8333f;
                a[c] += fbAmt * v;
            }
        }

        for (int c = 0; c < nch; ++c)
        {
            inEnv[c].process (a[c]);
            refDelay[c].push (a[c]);
        }

        // ------------------------------------------------------------ oversampled crush core
        float up[2][Oversampler::kMaxFactor];
        const float dg[2] { driveGainSm[0].next(), driveGainSm[1].next() };
        const float rMix  = reducerMixSm.next();
        const float aaMix = aaMixSm.next();

        for (int c = 0; c < nch; ++c)
        {
            if (F > 1) os[c].upsample (a[c], up[c]);
            else       up[c][0] = a[c];
        }

        for (int j = 0; j < F; ++j)
        {
            if (rMix > 0.0f)
                advanceClocks (nch);

            const bool flipShared = flipProbPerOsSample > 0.0f && flipRng.uni() < flipProbPerOsSample;

            for (int c = 0; c < nch; ++c)
            {
                float v = saturate (up[c][j], params.driveMode, dg[c]);

                if (rMix > 0.0f)
                {
                    float vin = v;
                    if (aaMix > 0.0f)
                    {
                        const float f = aaS2[c].lowpass (aaS1[c].lowpass (v, aaC1), aaC2);
                        vin = v + aaMix * (f - v);
                    }
                    const float r = reduce (c, vin, nch);
                    v += rMix * (r - v);
                }
                else
                {
                    // keep the reducer primed with the live signal so it engages without a jump
                    auto& rc = red[c];
                    rc.held[0] = rc.held[1] = rc.held[2] = rc.held[3] = v;
                    rc.xPrev = v;
                    rc.captured = (j == 0);
                }

                if (noiseLevel > 0.0f)
                {
                    const int src = linked ? 0 : c;
                    if (c == src && red[c].captured)
                    {
                        uint32_t s = lfsr[src];
                        const uint32_t bit = (s ^ (s >> 1)) & 1u;
                        s = (s >> 1) | (bit << 14);
                        lfsr[src] = s;
                        noiseVal[src] = (s & 1u) ? 1.0f : -1.0f;
                    }
                    v += noiseLevel * std::min (1.0f, inEnv[c].env * 1.5f) * noiseVal[src];
                }

                bool fl = linked ? flipShared
                                 : (flipProbPerOsSample > 0.0f && flipRng.uni() < flipProbPerOsSample);
                fl = fl && inEnv[c].env > 0.003f;
                up[c][j] = quantize (v, qc[c], qs[c], qRng[c], fl);
            }
        }

        float w[2] { 0, 0 };
        for (int c = 0; c < nch; ++c)
        {
            float core = F > 1 ? os[c].downsample (up[c]) : up[c][0];
            padDelay[c].push (core);
            core = padDelay[c].read (pad + 1);

            // remove only the DC/infrasonic part that the processing *added*
            const float ref = refDelay[c].read (kLatency + 1);
            const float err = core - ref;
            core -= dcErr[c].process (err);
            const float e2 = core - ref;
            errAcc += e2 * e2;
            refAcc += ref * ref;

            core = glitch.ch[c].process (core);
            w[c] = freezer[c].process (core, freezeOn, freezeLen);
        }

        if (ms)
        {
            const float m = w[0], s = w[1];
            w[0] = m + s;
            w[1] = m - s;
        }

        // ------------------------------------------------------------ post filter
        const float postMix = postOnSm.next();
        if (postMix > 0.0f)
            for (int c = 0; c < nch; ++c)
            {
                const float f = postS[c].process (w[c], postC[c], params.postType);
                w[c] += postMix * (f - w[c]);
            }

        // ------------------------------------------------------------ width
        const float wdt = widthSm.next();
        if (nch == 2)
        {
            const float m = (w[0] + w[1]) * 0.5f;
            const float s = (w[0] - w[1]) * 0.5f * wdt;
            w[0] = m + s;
            w[1] = m - s;
        }

        for (int c = 0; c < nch; ++c)
            fbDelay[c].push (w[c]);

        // ------------------------------------------------------------ auto gain
        {
            float dp = 0.0f, wp = 0.0f;
            for (int c = 0; c < nch; ++c) { dp += x[c] * x[c]; wp += w[c] * w[c]; }
            dryPow.process (dp / (float) nch);
            wetPow.process (wp / (float) nch);
            autoGain += autoGainCoeff * (autoGainTarget - autoGain);
        }

        // ------------------------------------------------------------ declick + mix + output
        const float mixV = mixSm.next();
        const float og   = outGainSm.next();
        const bool  declicking = fadeIn < 1.0f || declickEnv > 1.0e-5f;
        float monoOut = 0.0f, monoIn = 0.0f;

        for (int c = 0; c < nch; ++c)
        {
            float wet = w[c] * autoGain;
            if (declicking)
                wet = wet * fadeIn + declickHold[c] * declickEnv;
            lastWet[c] = wet;

            float o = (dry[c] + mixV * (wet - dry[c])) * og;
            if (params.guard) o = guardClip (o);
            if (! (std::abs (o) < 1.0e5f)) { faultDetected = true; o = 0.0f; }
            io[c][n] = o;
            outPk[c] = std::max (outPk[c], std::abs (o));
            monoOut += o;
            monoIn  += dry[c];
        }

        if (declicking)
        {
            fadeIn = std::min (1.0f, fadeIn + fadeInStep);
            declickEnv *= declickDecay;
        }

        const float inv = 1.0f / (float) nch;
        meters.scopeOut[(size_t) sw].store (monoOut * inv, std::memory_order_relaxed);
        meters.scopeIn[(size_t) sw].store (monoIn * inv, std::memory_order_relaxed);
        sw = (sw + 1) & scopeMask;
    }

    meters.scopeWrite.store (sw, std::memory_order_release);
    for (int c = 0; c < 2; ++c)
    {
        const int src = c < nch ? c : 0;
        meters.inPeak[c].store (std::max (meters.inPeak[c].load (std::memory_order_relaxed), inPk[src]), std::memory_order_relaxed);
        meters.outPeak[c].store (std::max (meters.outPeak[c].load (std::memory_order_relaxed), outPk[src]), std::memory_order_relaxed);
    }
    const float rp = refPowM.z;
    meters.processLevel.store (rp > 1.0e-9f ? std::min (1.0f, std::sqrt (errPowM.z / rp)) : 0.0f, std::memory_order_relaxed);
    meters.glitchType.store (glitch.ch[0].activeType(), std::memory_order_relaxed);
    meters.freezeActive.store (freezer[0].isActive() ? 1 : 0, std::memory_order_relaxed);
    meters.autoGainDb.store (gainToDb (autoGain), std::memory_order_relaxed);

    if (faultDetected)
    {
        // a non-finite value escaped somewhere: silence this block and restart cleanly
        for (int c = 0; c < nch; ++c)
            std::fill (io[c], io[c] + numSamples, 0.0f);
        resetStatesAfterFault();
        faultDetected = false;
    }
}

} // namespace corrotti::dsp
