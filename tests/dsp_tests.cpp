// =============================================================================
//  CORROTTI BITCRUSH - offline DSP test-suite (no JUCE required)
//
//  Build:  cmake -S tests -B build-tests && cmake --build build-tests
//  Run:    ./build-tests/corrotti_dsp_tests
// =============================================================================
#include "../Source/dsp/Engine.h"
#include "../Source/core/FactoryPresets.h"
#include "../Source/core/ParamMapping.h"
#include "../Source/core/ParamSpecs.h"
#include "../Source/core/Randomizer.h"

#include <chrono>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace corrotti;
using namespace corrotti::dsp;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } } while (0)

static double toDb (double g) { return g > 1.0e-15 ? 20.0 * std::log10 (g) : -300.0; }

static void defaults (float* v)
{
    for (int i = 0; i < kNumParams; ++i) v[i] = spec (i).defaultValue;
}

// run the engine over a mono/stereo buffer in random sized blocks
static void runEngine (Engine& e, std::vector<float>& L, std::vector<float>& R, int nch, Rng& rng,
                       int maxBlock = 512, bool playing = false, double bpm = 128.0)
{
    const int N = (int) L.size();
    int pos = 0;
    double ppq = 0.0;
    while (pos < N)
    {
        const int n = std::min (N - pos, 1 + rng.below (maxBlock));
        float* ch[2] { L.data() + pos, R.data() + pos };
        Transport t; t.isPlaying = playing; t.hasPpq = playing; t.bpm = bpm; t.ppq = ppq;
        e.process (ch, nch, n, t);
        ppq += (double) n / 44100.0 * bpm / 60.0;
        pos += n;
    }
}

// -----------------------------------------------------------------------------
static void testPresets()
{
    std::printf ("[presets]\n");
    std::map<std::string, int> perCat;
    for (int i = 0; i < numFactoryPresets(); ++i)
    {
        const auto& p = factoryPreset (i);
        float v[kNumParams];
        defaults (v);
        setPresetDefaults (v);
        std::string err;
        const bool ok = parsePresetData (p.data, v, &err);
        CHECK (ok, "preset '%s' does not parse: %s", p.name, err.c_str());
        ++perCat[p.category];
        for (int k = 0; k < kNumParams; ++k)
            CHECK (v[k] >= spec (k).minValue && v[k] <= spec (k).maxValue, "preset '%s' param %s out of range", p.name, spec (k).id);
    }
    std::printf ("  %d factory presets\n", numFactoryPresets());
    for (auto& [c, n] : perCat) std::printf ("    %-24s %d\n", c.c_str(), n);
    CHECK (numFactoryPresets() >= 41, "need at least 40 presets + init");
}

static void testParamRoundTrip()
{
    std::printf ("[param mapping]\n");
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& s = spec (i);
        CHECK (indexOf (s.id) == i, "indexOf mismatch for %s", s.id);
        for (float n : { 0.0f, 0.13f, 0.5f, 0.77f, 1.0f })
        {
            const float v  = fromNormalised (i, n);
            const float n2 = toNormalised (i, v);
            const float v2 = fromNormalised (i, n2);
            CHECK (std::abs (v2 - v) <= 1.0e-3f * std::max (1.0f, std::abs (v)), "round trip %s n=%.2f v=%f v2=%f", s.id, n, v, v2);
        }
        // exact, idempotent round trips (required for clean host automation + undo/redo)
        Rng rr ((uint64_t) i + 99);
        for (int k = 0; k < 2000; ++k)
        {
            const float v  = fromNormalised (i, rr.uni());
            const float v2 = fromNormalised (i, toNormalised (i, v));
            CHECK (v2 == v, "inexact round trip %s: %.9g -> %.9g", s.id, v, v2);
            CHECK (snapToLegal (i, v) == v, "snap not idempotent %s", s.id);
            if (failures > 30) return;
        }
        const float d = s.defaultValue;
        CHECK (snapToLegal (i, d) == d, "default of %s is not on the snap grid", s.id);
        CHECK (d >= s.minValue && d <= s.maxValue, "default out of range %s", s.id);
        const std::string txt = formatValue (i, d);
        CHECK (! txt.empty(), "empty text for %s", s.id);
    }
    std::printf ("  %d parameters ok\n", (int) kNumParams);
}

// -----------------------------------------------------------------------------
static void testRandomizer()
{
    std::printf ("[randomizer]\n");
    int crushing = 0;
    for (int it = 0; it < 500; ++it)
    {
        float v[kNumParams], orig[kNumParams];
        defaults (v);
        for (int i = 0; i < kNumParams; ++i) orig[i] = v[i];
        randomizeValues (v, 1.0f, (uint64_t) it * 7919u + 1u);
        for (int i = 0; i < kNumParams; ++i)
        {
            const auto& s = spec (i);
            CHECK (v[i] >= s.minValue && v[i] <= s.maxValue, "randomized %s out of range", s.id);
            if (! s.randomizable) CHECK (v[i] == orig[i], "%s must not be randomized", s.id);
        }
        if (v[pBits] < 12.0f || v[pRate] < 24000.0f) ++crushing;
        float w[kNumParams]; defaults (w);
        randomizeValues (w, 0.0f, 5);
        for (int i = 0; i < kNumParams; ++i) CHECK (w[i] == orig[i], "amount 0 changed %s", spec (i).id);
    }
    std::printf ("  500 random patches in range, %d%% audibly crushing\n", crushing / 5);
    CHECK (crushing == 500, "randomizer produced a transparent patch");
}

// -----------------------------------------------------------------------------
static void testOversampler()
{
    std::printf ("[oversampler] round trip gain (dB) and latency\n");
    const double fs = 44100.0;
    for (int st = 1; st <= 3; ++st)
    {
        Oversampler os;
        os.prepare();
        os.setStages (st);
        const int lat = Oversampler::latencyFor (st);
        std::printf ("  %dx latency %d :", 1 << st, lat);
        for (double f : { 100.0, 1000.0, 5000.0, 10000.0, 15000.0, 18000.0, 20000.0 })
        {
            os.reset();
            const int N = 16384;
            std::vector<float> in ((size_t) N), out ((size_t) N);
            for (int n = 0; n < N; ++n) in[(size_t) n] = (float) (0.5 * std::sin (kTwoPi * f * n / fs));
            float buf[8];
            for (int n = 0; n < N; ++n) { os.upsample (in[(size_t) n], buf); out[(size_t) n] = os.downsample (buf); }
            // gain from rms; alignment error at the reported latency
            double pi = 0, po = 0, pe = 0;
            for (int n = 4096; n < N; ++n)
            {
                pi += in[(size_t) n - (size_t) lat] * (double) in[(size_t) n - (size_t) lat];
                po += out[(size_t) n] * (double) out[(size_t) n];
                const double e = out[(size_t) n] - in[(size_t) n - (size_t) lat];
                pe += e * e;
            }
            const double g = toDb (std::sqrt (po / pi));
            std::printf (" %gk:%+.2f", f / 1000.0, g);
            if (f <= 10000.0)
                CHECK (toDb (std::sqrt (pe / pi)) < -60.0, "%dx misaligned/coloured at %g Hz (err %.1f dB)", 1 << st, f, toDb (std::sqrt (pe / pi)));
        }
        std::printf ("\n");
    }

    // image rejection: sine at 15 kHz through a nonlinearity -> alias energy
    std::printf ("  aliasing of a 15 kHz sine through hard clip (lower = better):");
    for (int st = 0; st <= 3; ++st)
    {
        Oversampler os; os.prepare(); os.setStages (st);
        const int N = 32768, F = 1 << st;
        std::vector<double> y ((size_t) N);
        float buf[8];
        for (int n = 0; n < N; ++n)
        {
            const float x = (float) (0.9 * std::sin (kTwoPi * 15000.0 * n / 44100.0));
            if (st == 0) { y[(size_t) n] = std::clamp (x * 4.0f, -1.0f, 1.0f); continue; }
            os.upsample (x, buf);
            for (int j = 0; j < F; ++j) buf[j] = std::clamp (buf[j] * 4.0f, -1.0f, 1.0f);
            y[(size_t) n] = os.downsample (buf);
        }
        // energy below 12 kHz (only aliases live there: harmonics of 15k are 30k+)
        // crude DFT on a few bins
        // Hann windowed DFT: alias energy below 12 kHz relative to the 15 kHz fundamental
        auto bin = [&] (double f)
        {
            double re = 0, im = 0;
            for (int n = 8192; n < N; ++n)
            {
                const double w = 0.5 - 0.5 * std::cos (kTwoPi * (n - 8192) / (double) (N - 8192));
                re += w * y[(size_t) n] * std::cos (kTwoPi * f * n / 44100.0);
                im += w * y[(size_t) n] * std::sin (kTwoPi * f * n / 44100.0);
            }
            return re * re + im * im;
        };
        double alias = 0;
        for (int b = 1; b < 240; ++b) alias += bin (b * 50.0);
        const double fund = bin (15000.0);
        std::printf (" %dx:%.1fdB", F, 10.0 * std::log10 (alias / fund + 1e-30));
    }
    std::printf ("\n");
}

// -----------------------------------------------------------------------------
static void testTransparency()
{
    std::printf ("[transparency] defaults, mix 100%%\n");
    for (int osSetting = 0; osSetting <= 3; ++osSetting)
    {
        auto e = std::make_unique<Engine>();
        e->prepare (44100.0, 512);
        float v[kNumParams]; defaults (v);
        v[pOversampling] = (float) osSetting;
        e->setParameters (makeEngineParams (v));
        const int N = 44100;
        std::vector<float> L ((size_t) N), R ((size_t) N), inL ((size_t) N);
        for (int n = 0; n < N; ++n) { L[(size_t) n] = (float) (0.5 * std::sin (kTwoPi * 1000.0 * n / 44100.0)); R[(size_t) n] = L[(size_t) n] * 0.7f; }
        inL = L;
        Rng rng (7);
        runEngine (*e, L, R, 2, rng);
        const int lat = e->getLatencySamples();
        double pe = 0, pi = 0;
        for (int n = 8000; n < N; ++n) { const double d = L[(size_t) n] - inL[(size_t) n - (size_t) lat]; pe += d * d; pi += inL[(size_t) n] * (double) inL[(size_t) n]; }
        const double err = toDb (std::sqrt (pe / pi));
        std::printf ("  OS %dx: residual %.1f dB (latency %d)\n", 1 << osSetting, err, lat);
        CHECK (err < -70.0, "defaults are not transparent at OS %dx (%.1f dB)", 1 << osSetting, err);
    }
    // mix 0 must be exact (delayed dry)
    {
        auto e = std::make_unique<Engine>();
        e->prepare (48000.0, 256);
        float v[kNumParams]; defaults (v);
        v[pMix] = 0.0f; v[pBits] = 3.0f; v[pRate] = 4000.0f; v[pDrive] = 20.0f;
        e->setParameters (makeEngineParams (v));
        const int N = 20000;
        std::vector<float> L ((size_t) N), R ((size_t) N), in ((size_t) N);
        Rng r (3);
        for (int n = 0; n < N; ++n) { L[(size_t) n] = r.bi() * 0.5f; R[(size_t) n] = r.bi() * 0.5f; }
        in = L;
        Rng rng (9);
        runEngine (*e, L, R, 2, rng);
        double maxErr = 0;
        const int lat = e->getLatencySamples();
        for (int n = 4000; n < N; ++n) maxErr = std::max (maxErr, (double) std::abs (L[(size_t) n] - in[(size_t) n - (size_t) lat]));
        std::printf ("  mix 0%%: max deviation from delayed dry %.2e\n", maxErr);
        CHECK (maxErr < 1.0e-6, "mix 0 is not the aligned dry signal");
    }
}

// -----------------------------------------------------------------------------
static void testQuantizer()
{
    std::printf ("[quantizer]\n");
    for (float bits : { 1.0f, 2.0f, 4.0f, 8.0f })
    {
        QuantConfig c; c.set (bits, qmRound, dtOff);
        QuantChannelState st; Rng r;
        const double step = std::exp2 (1.0 - bits);
        int bad = 0;
        std::map<long long, int> levels;
        for (int i = -1000; i <= 1000; ++i)
        {
            const float x = (float) i / 1000.0f;
            const double q = quantize (x, c, st, r, false);
            const double k = q / step;
            if (std::abs (k - std::round (k)) > 1.0e-9) ++bad;
            levels[std::llround (k)]++;
        }
        std::printf ("  Round %2.0f bit -> %zu levels\n", bits, levels.size());
        CHECK (bad == 0, "round %g bit not on grid", bits);
    }
    {
        QuantConfig c; c.set (1.0f, qmMidRise, dtOff);
        QuantChannelState st; Rng r;
        std::map<float, int> lv;
        for (int i = -100; i <= 100; ++i) lv[quantize ((float) i / 100.0f, c, st, r, false)]++;
        std::printf ("  Mid-Rise 1 bit -> %zu levels (square wave)\n", lv.size());
        CHECK (lv.size() == 2, "1-bit mid-rise must have 2 levels");
    }
    // 24 bit is effectively transparent
    {
        QuantConfig c; c.set (24.0f, qmRound, dtOff);
        QuantChannelState st; Rng r;
        double m = 0;
        for (int i = 0; i < 1000; ++i) { const float x = std::sin ((float) i * 0.01f) * 0.7f; m = std::max (m, (double) std::abs (quantize (x, c, st, r, false) - x)); }
        std::printf ("  24 bit max error %.2e\n", m);
        CHECK (m < 1.0e-6, "24 bit error too large");
    }
    // dither modes produce bounded output & noise shaping keeps error bounded at 2 bit
    for (int d = dtRect; d <= dtShaped; ++d)
    {
        QuantConfig c; c.set (2.0f, qmRound, d);
        QuantChannelState st; Rng r (11);
        double m = 0;
        for (int i = 0; i < 100000; ++i) m = std::max (m, (double) std::abs (quantize (r.bi(), c, st, r, false)));
        CHECK (m <= 1.5, "dither %d output unbounded", d);
    }
    // transfer curves for all modes are monotonic
    for (int m = 0; m < kNumQuantModes; ++m)
    {
        double prev = -10;
        bool mono = true;
        for (int i = -500; i <= 500; ++i) { const double y = quantizeTransfer (i / 500.0, 3.0f, m); if (y < prev - 1e-12) mono = false; prev = y; }
        CHECK (mono, "transfer curve mode %d not monotonic", m);
    }
}

// -----------------------------------------------------------------------------
static void testDecimator()
{
    std::printf ("[sample-rate reducer]\n");
    for (int dsMode = 0; dsMode <= 1; ++dsMode)
    {
        auto e = std::make_unique<Engine>();
        e->prepare (44100.0, 512);
        float v[kNumParams]; defaults (v);
        v[pRate] = 1000.0f; v[pOversampling] = 0; v[pDsMode] = (float) dsMode; v[pInterp] = 0;
        e->setParameters (makeEngineParams (v));
        const int N = 44100;
        std::vector<float> L ((size_t) N), R ((size_t) N);
        for (int n = 0; n < N; ++n) L[(size_t) n] = R[(size_t) n] = (float) (0.5 * std::sin (kTwoPi * 97.0 * n / 44100.0));
        Rng rng (1);
        runEngine (*e, L, R, 2, rng);
        int changes = 0;
        for (int n = 10000; n < N; ++n) if (std::abs (L[(size_t) n] - L[(size_t) n - 1]) > 1.0e-3f) ++changes;
        const double rate = changes / ((N - 10000) / 44100.0);
        std::printf ("  %s: measured update rate %.0f Hz (target 1000)\n", dsMode ? "Aggressive" : "Classic", rate);
        CHECK (std::abs (rate - 1000.0) < 60.0, "update rate wrong");
    }
}

// -----------------------------------------------------------------------------
static void testFuzz()
{
    std::printf ("[fuzz] random settings, signals, sample rates and block sizes\n");
    Rng rng (12345);
    const double rates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 };
    double worst = 0.0;
    int runs = 0;
    const int failuresBefore = failures;
    for (int iter = 0; iter < 400; ++iter)
    {
        const double fs = rates[rng.below (5)];
        auto e = std::make_unique<Engine>();
        e->prepare (fs, 4096);
        const int nch = rng.chance (0.2f) ? 1 : 2;
        const int N = (int) (fs * 0.35);
        std::vector<float> L ((size_t) N), R ((size_t) N);
        const int sig = rng.below (6);
        for (int n = 0; n < N; ++n)
        {
            float x = 0;
            switch (sig)
            {
                case 0: x = rng.bi(); break;                                                   // noise
                case 1: x = (float) std::sin (kTwoPi * 55.0 * n / fs) * 0.9f; break;            // bass
                case 2: x = (n % 5000) == 0 ? 1.0f : 0.0f; break;                               // impulses
                case 3: x = 0.0f; break;                                                        // silence
                case 4: x = ((n / 300) & 1) ? 1.0f : -1.0f; break;                              // full scale square
                default: x = 0.8f; break;                                                       // DC
            }
            L[(size_t) n] = x; R[(size_t) n] = sig == 0 ? rng.bi() : x;
        }
        float v[kNumParams];
        for (int k = 0; k < kNumParams; ++k) v[k] = fromNormalised (k, rng.uni());
        if (rng.chance (0.3f)) { v[pFeedback] = 95.0f; v[pDrive] = 36.0f; v[pPostRes] = 100.0f; v[pPreRes] = 100.0f; }
        const bool guard = v[pGuard] >= 0.5f;
        // change parameters a few times while running (preset switching / automation)
        int pos = 0;
        while (pos < N)
        {
            if (rng.chance (0.15f)) { for (int k = 0; k < kNumParams; ++k) if (rng.chance (0.3f)) v[k] = fromNormalised (k, rng.uni()); v[pGuard] = guard ? 1.0f : 0.0f; }
            e->setParameters (makeEngineParams (v));
            const int n = std::min (N - pos, 1 + rng.below (rng.chance (0.1f) ? 4096 : 600));
            float* ch[2] { L.data() + pos, R.data() + pos };
            Transport t; t.isPlaying = rng.chance (0.5f); t.hasPpq = t.isPlaying; t.bpm = 60.0 + rng.uni() * 140.0; t.ppq = pos / fs * t.bpm / 60.0;
            e->process (ch, nch, n, t);
            pos += n;
        }
        for (int n = 0; n < N; ++n)
        {
            const float a = std::max (std::abs (L[(size_t) n]), nch > 1 ? std::abs (R[(size_t) n]) : 0.0f);
            CHECK (std::isfinite (L[(size_t) n]) && std::isfinite (R[(size_t) n]), "non finite output (iter %d)", iter);
            if (guard) CHECK (a <= 1.0001f, "guard exceeded: %f (iter %d)", a, iter);
            worst = std::max (worst, (double) a);
            if (failures - failuresBefore > 20) return;
        }
        ++runs;
    }
    std::printf ("  %d runs, worst peak %.2f (%.1f dBFS)\n", runs, worst, toDb (worst));
    CHECK (worst < 64.0, "output not bounded");
}

// -----------------------------------------------------------------------------
static void testFeatures()
{
    std::printf ("[features] glitch / freeze / feedback produce audible change and stay bounded\n");
    struct Case { const char* name; std::vector<std::pair<int, float>> set; };
    const Case cases[] = {
        { "stutter",    { { pGStutter, 100 } } },
        { "random",     { { pGRandom, 100 } } },
        { "hold",       { { pGHold, 100 } } },
        { "pitch",      { { pGPitch, 100 } } },
        { "corrupt",    { { pGCorrupt, 100 } } },
        { "bitflip",    { { pGFlip, 100 }, { pBits, 8 } } },
        { "noise",      { { pGNoise, 100 }, { pRate, 8000 } } },
        { "freeze",     { { pFreeze, 1 } } },
        { "feedback",   { { pFeedback, 95 }, { pFbTime, 30 }, { pBits, 6 } } },
        { "lfo->bits",  { { pM1Bits, 100 }, { pL1Rate, 4 }, { pBits, 8 } } },
        { "mid/side",   { { pStereoMode, 1 }, { pBits, 5 }, { pLink, 0 }, { pOffset, 50 } } },
        { "jitter",     { { pRate, 6000 }, { pJitter, 100 } } },
    };
    for (const auto& cs : cases)
    {
        auto e = std::make_unique<Engine>();
        e->prepare (44100.0, 512);
        float v[kNumParams]; defaults (v);
        for (auto& [k, val] : cs.set) v[k] = val;
        e->setParameters (makeEngineParams (v));
        const int N = 44100 * 2;
        std::vector<float> L ((size_t) N), R ((size_t) N), in;
        for (int n = 0; n < N; ++n)
        {
            const double t = n / 44100.0;
            L[(size_t) n] = (float) (0.4 * std::sin (kTwoPi * 220.0 * t) + 0.2 * std::sin (kTwoPi * 3.0 * t) * std::sin (kTwoPi * 660.0 * t));
            R[(size_t) n] = (float) (0.4 * std::sin (kTwoPi * 330.0 * t));
        }
        in = L;
        Rng rng (5);
        runEngine (*e, L, R, 2, rng, 512, true, 128.0);
        double diff = 0, ref = 0, pk = 0;
        for (int n = 4410; n < N; ++n)
        {
            const double d = L[(size_t) n] - in[(size_t) n - (size_t) e->getLatencySamples()];
            diff += d * d; ref += in[(size_t) n] * (double) in[(size_t) n];
            pk = std::max (pk, (double) std::abs (L[(size_t) n]));
        }
        const double ch = toDb (std::sqrt (diff / ref));
        std::printf ("  %-10s change %6.1f dB  peak %5.2f\n", cs.name, ch, pk);
        CHECK (ch > -40.0, "%s has no audible effect", cs.name);
        CHECK (pk <= 1.0001, "%s exceeded the guard", cs.name);
    }
}

// -----------------------------------------------------------------------------
static void testClicks()
{
    std::printf ("[declick] discrete switches on a quiet sine\n");
    auto e = std::make_unique<Engine>();
    e->prepare (44100.0, 512);
    float v[kNumParams]; defaults (v);
    v[pBits] = 12; v[pRate] = 30000;
    const int N = 44100 * 2, B = 256;
    std::vector<float> L ((size_t) N), R ((size_t) N);
    for (int n = 0; n < N; ++n) L[(size_t) n] = R[(size_t) n] = (float) (0.3 * std::sin (kTwoPi * 200.0 * n / 44100.0));
    double maxStep = 0;
    for (int pos = 0, blk = 0; pos < N; pos += B, ++blk)
    {
        if (blk % 20 == 10)
        {
            v[pDriveMode] = (float) ((int) v[pDriveMode] % 3 + 1);
            v[pQMode]     = (float) (((int) v[pQMode] + 1) % 3);
            v[pInterp]    = (float) (((int) v[pInterp] + 1) % 3);
        }
        e->setParameters (makeEngineParams (v));
        float* ch[2] { L.data() + pos, R.data() + pos };
        e->process (ch, 2, std::min (B, N - pos), Transport());
    }
    for (int n = 8000; n < N; ++n) maxStep = std::max (maxStep, (double) std::abs (L[(size_t) n] - L[(size_t) n - 1]));
    const double sineStep = 0.3 * kTwoPi * 200.0 / 44100.0;
    std::printf ("  max sample step %.4f (sine slope %.4f)\n", maxStep, sineStep);
    CHECK (maxStep < 0.12, "audible click on mode switch");
}

// -----------------------------------------------------------------------------
static void testPerformance()
{
    std::printf ("[performance] stereo, 44.1 kHz, 512-sample blocks\n");
    struct Cfg { const char* name; int os; bool heavy; };
    for (const Cfg c : { Cfg { "1x light", 0, false }, Cfg { "2x typical", 1, false }, Cfg { "4x full", 2, true }, Cfg { "8x worst case", 3, true } })
    {
        auto e = std::make_unique<Engine>();
        e->prepare (44100.0, 512);
        float v[kNumParams]; defaults (v);
        v[pOversampling] = (float) c.os; v[pBits] = 6; v[pRate] = 11025; v[pDrive] = 12; v[pDriveMode] = 1;
        if (c.heavy)
        {
            v[pQMode] = 4; v[pDither] = 4; v[pInterp] = 2; v[pAntiAlias] = 1; v[pJitter] = 40;
            v[pPreOn] = v[pPostOn] = 1; v[pFeedback] = 40; v[pGStutter] = 50; v[pGPitch] = 50; v[pGCorrupt] = 50;
            v[pGNoise] = 30; v[pGFlip] = 30; v[pM1Bits] = 50; v[pM2Rate] = 50; v[pStereoMode] = 1; v[pLink] = 0;
        }
        e->setParameters (makeEngineParams (v));
        const int seconds = 10, N = 44100 * seconds;
        std::vector<float> L ((size_t) N), R ((size_t) N);
        Rng r (1);
        for (int n = 0; n < N; ++n) { L[(size_t) n] = r.bi() * 0.5f; R[(size_t) n] = r.bi() * 0.5f; }
        const auto t0 = std::chrono::steady_clock::now();
        for (int pos = 0; pos < N; pos += 512)
        {
            float* ch[2] { L.data() + pos, R.data() + pos };
            e->process (ch, 2, std::min (512, N - pos), Transport());
        }
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  %-14s %.2f%% of one core\n", c.name, 100.0 * s / seconds);
    }
}

int main()
{
    std::printf ("CORROTTI BITCRUSH - DSP test-suite\n\n");
    testPresets();
    testParamRoundTrip();
    testRandomizer();
    testOversampler();
    testQuantizer();
    testDecimator();
    testTransparency();
    testFeatures();
    testClicks();
    testFuzz();
    testPerformance();
    std::printf ("\n%s (%d failures)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED", failures);
    return failures == 0 ? 0 : 1;
}
