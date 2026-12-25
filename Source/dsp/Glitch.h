// =============================================================================
//  CORROTTI BITCRUSH - Glitch.h
//  Grid based glitch event engine (stutter, varispeed pitch artifacts,
//  console-crash sample hold, data corruption, reverse / gate / tape-stop /
//  crush jumps) + Freeze looper. All memory allocated in prepare().
// =============================================================================
#pragma once

#include "DspUtil.h"

namespace corrotti::dsp
{

enum GlitchEventType
{
    geNone = 0, geStutter, gePitch, geHold, geCorrupt,
    geReverse, geGate, geTapeStop, geCrushJump
};

struct GlitchSettings
{
    float random = 0.0f, stutter = 0.0f, hold = 0.0f, pitch = 0.0f, corrupt = 0.0f;
    bool  link = true;
};

struct GlitchEvent
{
    int    type = geNone;
    int    length = 0, pos = 0, fade = 64;
    // loops (stutter / hold)
    int    loopStart = 0, loopLen = 1, sliceFade = 0;
    // varispeed (pitch / reverse / tape stop)
    double readPos = 0.0, speed = 1.0, speedSlope = 0.0;
    // corruption
    int    corruptMode = 0, bit = 8, chunkLen = 256, chunkPos = 0, jump = 0;
    uint32_t mask = 0;
    float  intensity = 1.0f;
    bool   chunkDrop = false;
    float  chunkGain = 1.0f;
    // gate
    int    gateLen = 1;
    // crush jump (applied by the engine to the crush core)
    float  bitsDrop = 0.0f, rateMul = 1.0f;
};

class GlitchChannel
{
public:
    void prepare (double sampleRate)
    {
        int size = 1;
        while (size < (int) (sampleRate * 4.5)) size <<= 1;
        hist.assign ((size_t) size, 0.0f);
        mask = size - 1;
        sr = sampleRate;
        reset();
    }

    void reset() noexcept
    {
        std::fill (hist.begin(), hist.end(), 0.0f);
        write = 0;
        ev = GlitchEvent();
    }

    void setSeed (uint64_t s) noexcept { rng.setSeed (s); }
    int  writeIndex() const noexcept   { return write; }
    int  historyMask() const noexcept  { return mask; }

    void start (const GlitchEvent& e) noexcept { ev = e; ev.pos = 0; ev.chunkPos = 0; ev.chunkGain = 1.0f; }

    bool crushJump (float& bitsDrop, float& rateMul) const noexcept
    {
        if (ev.type == geCrushJump && ev.pos < ev.length)
        {
            bitsDrop = ev.bitsDrop;
            rateMul  = ev.rateMul;
            return true;
        }
        return false;
    }

    int activeType() const noexcept { return (ev.type != geNone && ev.pos < ev.length) ? ev.type : geNone; }

    inline float process (float x) noexcept
    {
        hist[(size_t) write] = x;
        write = (write + 1) & mask;

        if (ev.type == geNone || ev.type == geCrushJump)
        {
            if (ev.type == geCrushJump && ev.pos < ev.length) ++ev.pos;
            return x;
        }
        if (ev.pos >= ev.length)
        {
            ev.type = geNone;
            return x;
        }

        const float y = render (x);
        const int   p = ev.pos;
        float e = 1.0f;
        if (ev.fade > 0)
            e = std::min (1.0f, std::min ((float) p / (float) ev.fade, (float) (ev.length - p) / (float) ev.fade));
        ++ev.pos;
        return x + e * (y - x);
    }

    inline float readAt (double pos) const noexcept
    {
        const double fl = std::floor (pos);
        const auto   i  = (long long) fl;
        const float  f  = (float) (pos - fl);
        const float  a  = hist[(size_t) (i & mask)];
        const float  b  = hist[(size_t) ((i + 1) & mask)];
        return a + f * (b - a);
    }

private:
    inline float sampleAt (int idx) const noexcept { return hist[(size_t) (idx & mask)]; }

    float render (float x) noexcept
    {
        switch (ev.type)
        {
            case geStutter:
            {
                const int i = ev.pos % ev.loopLen;
                float s = sampleAt (ev.loopStart + i);
                if (ev.sliceFade > 0)
                {
                    const float g = std::min (1.0f, std::min ((float) i / (float) ev.sliceFade,
                                                              (float) (ev.loopLen - i) / (float) ev.sliceFade));
                    s *= g;
                }
                return s;
            }
            case geHold:
                return sampleAt (ev.loopStart + (ev.pos % ev.loopLen));

            case gePitch:
            case geReverse:
            case geTapeStop:
            {
                const float s = readAt (ev.readPos);
                ev.readPos += ev.speed;
                ev.speed = std::max (0.0, ev.speed + ev.speedSlope);
                return s;
            }

            case geGate:
            {
                const bool open = ((ev.pos / std::max (1, ev.gateLen)) & 1) == 0;
                ev.chunkGain += ((open ? 1.0f : 0.0f) - ev.chunkGain) * 0.08f;
                return x * ev.chunkGain;
            }

            case geCorrupt:
                return corrupt (x);

            default:
                return x;
        }
    }

    float corrupt (float x) noexcept
    {
        const auto s16 = (int) std::lround (std::clamp (x, -1.0f, 1.0f) * 32767.0f);
        float c = x;
        switch (ev.corruptMode)
        {
            case 0: // byte swap (endianness error)
            {
                const auto u  = (uint16_t) (int16_t) s16;
                const auto sw = (uint16_t) ((u >> 8) | (u << 8));
                c = (float) (int16_t) sw / 32768.0f;
                break;
            }
            case 1: // XOR mask on the upper byte
                c = (float) (int16_t) ((uint16_t) (int16_t) s16 ^ (uint16_t) ev.mask) / 32768.0f;
                break;
            case 2: // stuck bit
                c = (float) (int16_t) ((uint16_t) (int16_t) s16 | (uint16_t) (1u << ev.bit)) / 32768.0f;
                break;
            case 3: // packet loss
            {
                if (++ev.chunkPos >= ev.chunkLen)
                {
                    ev.chunkPos  = 0;
                    ev.chunkLen  = (int) ((64 + rng.below (960)) * sr / 44100.0) + 1;
                    ev.chunkDrop = rng.chance (0.55f);
                }
                ev.chunkGain += ((ev.chunkDrop ? 0.0f : 1.0f) - ev.chunkGain) * 0.1f;
                c = x * ev.chunkGain;
                break;
            }
            case 4: // scrambled packets
            default:
            {
                if (++ev.chunkPos >= ev.chunkLen)
                {
                    ev.chunkPos = 0;
                    ev.chunkLen = (int) ((48 + rng.below (400)) * sr / 44100.0) + 1;
                    const int maxJump = std::max (ev.chunkLen + 1, (int) (0.06 * sr));
                    ev.jump = ev.chunkLen + rng.below (maxJump);
                }
                c = sampleAt (write - 1 - ev.jump);
                break;
            }
        }
        return x + ev.intensity * (c - x);
    }

    std::vector<float> hist;
    int mask = 0, write = 0;
    double sr = 44100.0;
    GlitchEvent ev;
    Rng rng;
};

class GlitchEngine
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& c : ch) c.prepare (sampleRate);
        reset();
    }

    void reset() noexcept
    {
        for (int i = 0; i < 2; ++i)
        {
            ch[i].reset();
            ch[i].setSeed (0xC0FFEEull + (uint64_t) i * 7919ull);
            rngCh[i].setSeed (0xBADC0DEull + (uint64_t) i * 104729ull);
        }
        rngShared.setSeed (0x5EED5EEDull);
    }

    /** Called on each grid tick. tickLength in samples. */
    void tick (int tickLength, const GlitchSettings& s, int numChannels) noexcept
    {
        const int len = std::min (tickLength, (int) (2.0 * sr));
        if (len < 16) return;

        if (s.link || numChannels < 2)
        {
            const GlitchEvent e = roll (rngShared, len, s, ch[0].writeIndex());
            for (int c = 0; c < numChannels; ++c) ch[c].start (e);
        }
        else
        {
            for (int c = 0; c < numChannels; ++c)
                ch[c].start (roll (rngCh[c], len, s, ch[c].writeIndex()));
        }
    }

    GlitchChannel ch[2];

private:
    static float curve (float a) noexcept { return a <= 0.0f ? 0.0f : 0.9f * std::pow (a, 1.5f); }

    template <size_t N>
    static float pick (Rng& r, const float (&arr)[N]) noexcept { return arr[(size_t) r.below ((int) N)]; }

    GlitchEvent roll (Rng& r, int len, const GlitchSettings& s, int w) noexcept
    {
        GlitchEvent e;
        const float p[5] = { curve (s.stutter), curve (s.pitch), curve (s.hold), curve (s.corrupt), curve (s.random) };
        float total = 0.0f;
        for (float v : p) total += v;
        if (total <= 0.0f) return e;
        const float scale = total > 0.95f ? 0.95f / total : 1.0f;

        const float u = r.uni();
        float acc = 0.0f;
        int chosen = -1;
        for (int i = 0; i < 5; ++i)
        {
            acc += p[i] * scale;
            if (u < acc) { chosen = i; break; }
        }
        if (chosen < 0) return e;

        const int histMask = ch[0].historyMask();
        e.length = len;
        e.fade   = std::max (8, std::min ((int) (0.0025 * sr), len / 4));

        switch (chosen)
        {
            case 0: // ---------------------------------------------------- stutter
            {
                const float divs[] = { 1.0f, 2.0f, 2.0f, 4.0f, 4.0f, 8.0f, 3.0f };
                e.type      = geStutter;
                e.loopLen   = std::max (16, (int) ((float) len / pick (r, divs)));
                e.loopStart = (w - e.loopLen) & histMask;
                e.sliceFade = std::min ((int) (0.0008 * sr) + 1, e.loopLen / 4);
                break;
            }
            case 1: // ---------------------------------------------------- pitch artifacts
            {
                const float speeds[] = { 0.5f, 2.0f, 0.75f, 1.5f, 0.5f, 2.0f, 1.335f, 0.667f };
                e.type  = gePitch;
                e.speed = (double) pick (r, speeds) * (1.0 + 0.025 * (double) r.bi());
                e.readPos = e.speed > 1.0 ? (double) w - (e.speed - 1.0) * (double) len - 4.0
                                          : (double) w - 2.0;
                break;
            }
            case 2: // ---------------------------------------------------- sample hold / console crash
            {
                const float frac[] = { 0.25f, 0.5f, 1.0f, 0.5f };
                e.type   = geHold;
                e.length = std::max (32, (int) ((float) len * pick (r, frac)));
                e.fade   = std::max (8, std::min ((int) (0.002 * sr), e.length / 4));
                e.loopLen = r.chance (0.25f) ? 1 : std::max (2, (int) ((0.5 + 7.5 * (double) r.uni()) * 0.001 * sr));
                e.loopStart = (w - e.loopLen) & histMask;
                break;
            }
            case 3: // ---------------------------------------------------- data corruption
            {
                const float frac[] = { 0.5f, 1.0f, 1.0f };
                e.type        = geCorrupt;
                e.length      = std::max (32, (int) ((float) len * pick (r, frac)));
                e.corruptMode = r.below (5);
                e.mask        = (r.next32() & 0x7F00u) | 0x0100u;
                e.bit         = 8 + r.below (7);
                e.intensity   = 0.55f + 0.45f * std::clamp (s.corrupt, 0.0f, 1.0f);
                e.chunkLen    = 1;
                break;
            }
            case 4: // ---------------------------------------------------- random glitch
            default:
            {
                switch (r.below (4))
                {
                    case 0:
                        e.type = geReverse; e.speed = -1.0; e.readPos = (double) w - 2.0;
                        break;
                    case 1:
                    {
                        const float g[] = { 4.0f, 8.0f, 16.0f, 6.0f };
                        e.type = geGate; e.gateLen = std::max (8, (int) ((float) len / pick (r, g)));
                        break;
                    }
                    case 2:
                        e.type = geTapeStop; e.speed = 1.0; e.speedSlope = -1.0 / (double) len;
                        e.readPos = (double) w - 2.0;
                        break;
                    default:
                    {
                        const float rm[] = { 0.5f, 0.25f, 0.125f, 0.0625f };
                        e.type = geCrushJump;
                        e.bitsDrop = 3.0f + 7.0f * r.uni();
                        e.rateMul  = pick (r, rm);
                        e.fade = 0;
                        break;
                    }
                }
                break;
            }
        }
        return e;
    }

    double sr = 44100.0;
    Rng rngShared, rngCh[2];
};

/** Freeze: captures the last N ms into a seamless crossfaded loop. */
class Freezer
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        int size = 1;
        while (size < (int) (sampleRate * 2.3)) size <<= 1;
        ring.assign ((size_t) size, 0.0f);
        mask = size - 1;
        loop.assign ((size_t) (sampleRate * 2.05) + 16, 0.0f);
        mixStep = (float) (1.0 / (0.012 * sampleRate));
        xfadeMax = std::max (8, (int) (0.02 * sampleRate));
        reset();
    }

    void reset() noexcept
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        w = 0; loopLen = 0; readIdx = 0; mix = 0.0f; prevOn = false;
        filled = 0; pendingLen = 0;
    }

    bool isActive() const noexcept { return mix > 0.0f; }

    inline float process (float x, bool on, int lengthSamples) noexcept
    {
        ring[(size_t) w] = x;
        w = (w + 1) & mask;
        if (filled < mask) ++filled;

        // rising edge: capture now if enough audio has been recorded, otherwise wait for it
        // (e.g. a session reloaded with Freeze ON must not loop the silence after reset)
        if (on && ! prevOn)
            pendingLen = std::clamp (lengthSamples, 64, (int) loop.size() - 8);
        if (! on)
            pendingLen = 0;
        if (pendingLen > 0 && filled >= pendingLen + xfadeMax + 1)
        {
            capture (pendingLen);
            pendingLen = 0;
        }
        prevOn = on;

        const float target = (on && loopLen > 0) ? 1.0f : 0.0f;
        if (mix < target)      mix = std::min (target, mix + mixStep);
        else if (mix > target) mix = std::max (target, mix - mixStep);

        if (mix <= 0.0f || loopLen <= 0)
            return x;

        const float l = loop[(size_t) readIdx];
        if (++readIdx >= loopLen) readIdx = 0;
        return x + mix * (l - x);
    }

private:
    void capture (int len) noexcept
    {
        const int L = std::clamp (len, 64, (int) loop.size() - 8);
        const int X = std::min (L / 4, xfadeMax);
        for (int i = 0; i < L; ++i)
            loop[(size_t) i] = ring[(size_t) ((w - L + i) & mask)];
        for (int i = 0; i < X; ++i)
        {
            const double t = ((double) i + 0.5) / (double) X;
            const auto a = (float) std::cos (t * kPi * 0.5);
            const auto b = (float) std::sin (t * kPi * 0.5);
            const int idx = L - X + i;
            const float pre = ring[(size_t) ((w - L - X + i) & mask)];
            loop[(size_t) idx] = loop[(size_t) idx] * a + pre * b;
        }
        loopLen = L;
        readIdx = 0;
    }

    std::vector<float> ring, loop;
    int mask = 0, w = 0, loopLen = 0, readIdx = 0, xfadeMax = 64, filled = 0, pendingLen = 0;
    float mix = 0.0f, mixStep = 0.001f;
    bool prevOn = false;
    double sr = 44100.0;
};

} // namespace corrotti::dsp
