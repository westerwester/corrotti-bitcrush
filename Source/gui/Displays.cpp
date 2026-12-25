// =============================================================================
//  CORROTTI BITCRUSH - Displays.cpp
// =============================================================================
#include "Displays.h"

#include "../dsp/Quantizer.h"
#include "../dsp/Saturator.h"

namespace corrotti::ui
{
using namespace juce;

namespace
{
    String rateText (float rate, double host)
    {
        if (rate >= (float) host * 0.999f) return "FULL";
        if (rate >= 1000.0f) return String (rate / 1000.0f, rate >= 10000.0f ? 1 : 2) + "k";
        return String (roundToInt (rate));
    }

    void dottedGrid (Graphics& g, Rectangle<float> d, int cols, int rows)
    {
        g.setColour (col::violet.withAlpha (0.16f));
        for (int i = 1; i < cols; ++i)
        {
            const float x = d.getX() + d.getWidth() * (float) i / (float) cols;
            for (float y = d.getY() + 2.0f; y < d.getBottom(); y += 4.0f)
                g.fillRect (x, y, 1.0f, 1.0f);
        }
        for (int j = 1; j < rows; ++j)
        {
            const float y = d.getY() + d.getHeight() * (float) j / (float) rows;
            for (float x = d.getX() + 2.0f; x < d.getRight(); x += 4.0f)
                g.fillRect (x, y, 1.0f, 1.0f);
        }
    }
}

// =============================================================================
ScopeDisplay::ScopeDisplay (CorrottiBitcrushProcessor& p) : proc (p)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void ScopeDisplay::timerCallback()
{
    auto& m = proc.getMeters();
    constexpr int mask = dsp::MeterData::kScopeSize - 1;
    const int w = m.scopeWrite.load (std::memory_order_acquire);
    for (int i = 0; i < kHist; ++i)
    {
        const auto idx = (size_t) ((w - kHist + i) & mask);
        in[(size_t) i]  = m.scopeIn[idx].load (std::memory_order_relaxed);
        out[(size_t) i] = m.scopeOut[idx].load (std::memory_order_relaxed);
    }
    effBits = m.effectiveBits.load (std::memory_order_relaxed);
    effRate = m.effectiveRate.load (std::memory_order_relaxed);

    // rising-edge trigger on the dry signal keeps periodic material still
    start = kHist - kWin;
    for (int i = kHist - kWin - 1; i > kHist - kWin - 1200 && i > 1; --i)
        if (in[(size_t) i - 1] < 0.0f && in[(size_t) i] >= 0.0f) { start = i; break; }

    float peak = 1.0e-4f;
    for (int i = start; i < start + kWin; ++i)
        peak = jmax (peak, std::abs (in[(size_t) i]), std::abs (out[(size_t) i]));
    const float target = jlimit (1.0f, 16.0f, 0.85f / peak);
    zoom += (target - zoom) * (target < zoom ? 0.5f : 0.08f);

    repaint();
}

void ScopeDisplay::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const double host = proc.getCurrentSampleRate();
    const int qmode   = roundToInt (proc.getParamValue (pQMode));
    const int os      = roundToInt (proc.getParamValue (pOversampling));

    // ---------------------------------------------------------------- readout
    auto head = r.removeFromTop (16.0f);
    g.setFont (mono (10.5f));
    g.setColour (col::textDim);
    g.drawText ("x" + String (zoom, 1), head.removeFromLeft (44.0f), Justification::centredLeft, false);
    String info;
    info << "SR " << rateText (effRate, host) << "  " << String (effBits, 1) << " BIT  OS " << (1 << os) << "x";
    g.setColour (col::acid);
    g.drawText (info, head, Justification::centredRight, false);

    // ---------------------------------------------------------------- screen
    const auto d = r.withTrimmedTop (3.0f);
    g.setColour (Colour (0xd8060414));
    g.fillRect (d);
    dottedGrid (g, d, 8, 4);

    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (d.toNearestInt());

    const float midY   = d.getCentreY();
    const float yScale = d.getHeight() * 0.46f * zoom;
    const float xStep  = d.getWidth() / (float) (kWin - 1);

    // quantisation levels
    if (effBits <= 7.0f && qmode <= dsp::qmFloor)
    {
        const double step = std::exp2 (1.0 - (double) effBits);
        if (step * yScale >= 4.0)
        {
            g.setColour (col::acid.withAlpha (0.12f));
            const double off = qmode == dsp::qmMidRise ? 0.5 * step : 0.0;
            for (double v = off; v <= 1.0 + 1.0e-9; v += step)
                for (double s : { v, -v })
                {
                    const float y = midY - (float) s * yScale;
                    if (y >= d.getY() && y <= d.getBottom())
                        g.fillRect (d.getX(), y, d.getWidth(), 1.0f);
                }
        }
    }

    // dry ghost
    Path pin;
    for (int i = 0; i < kWin; ++i)
    {
        const float x = d.getX() + (float) i * xStep;
        const float y = midY - in[(size_t) (start + i)] * yScale;
        if (i == 0) pin.startNewSubPath (x, y); else pin.lineTo (x, y);
    }
    g.setColour (col::ice.withAlpha (0.32f));
    g.strokePath (pin, PathStrokeType (1.0f));

    // crushed output as a staircase
    Path po;
    float prevY = midY - out[(size_t) start] * yScale;
    po.startNewSubPath (d.getX(), prevY);
    for (int i = 1; i < kWin; ++i)
    {
        const float x = d.getX() + (float) i * xStep;
        const float y = midY - out[(size_t) (start + i)] * yScale;
        po.lineTo (x, prevY);
        po.lineTo (x, y);
        prevY = y;
    }
    g.setColour (col::acid.withAlpha (0.18f));
    g.strokePath (po, PathStrokeType (4.0f));
    g.setColour (col::acid);
    g.strokePath (po, PathStrokeType (1.4f));

    // transfer curve inset
    auto inset = Rectangle<float> (d.getRight() - 52.0f, d.getY() + 5.0f, 46.0f, 46.0f);
    g.setColour (Colour (0xe0060414));
    g.fillRect (inset);
    g.setColour (col::edgeDim);
    g.drawRect (inset, 1.0f);
    Path tc;
    for (int i = 0; i <= 92; ++i)
    {
        const double x = -1.0 + 2.0 * i / 92.0;
        const double y = dsp::quantizeTransfer (x, jmax (1.0f, effBits), qmode);
        const float px = inset.getX() + 2.0f + (float) i / 92.0f * (inset.getWidth() - 4.0f);
        const float py = inset.getCentreY() - (float) jlimit (-1.0, 1.0, y) * (inset.getHeight() * 0.5f - 3.0f);
        if (i == 0) tc.startNewSubPath (px, py); else tc.lineTo (px, py);
    }
    g.setColour (col::magenta);
    g.strokePath (tc, PathStrokeType (1.2f));
    g.setFont (mono (8.5f));
    g.setColour (col::textDim);
    g.drawText ("Q(x)", inset.reduced (3.0f, 1.0f), Justification::bottomRight, false);

    g.setColour (col::edgeDim);
    g.drawRect (d, 1.0f);
}

// =============================================================================
LevelMeters::LevelMeters (CorrottiBitcrushProcessor& p) : proc (p)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void LevelMeters::timerCallback()
{
    auto& m = proc.getMeters();
    float pk[4] = { dsp::MeterData::takePeak (m.inPeak[0]),  dsp::MeterData::takePeak (m.inPeak[1]),
                    dsp::MeterData::takePeak (m.outPeak[0]), dsp::MeterData::takePeak (m.outPeak[1]) };
    for (int i = 0; i < 4; ++i)
    {
        const float db = dsp::gainToDb (pk[i]);
        levelDb[i] = jmax (db, levelDb[i] - 1.6f);
        if (db >= holdDb[i]) { holdDb[i] = db; holdFrames[i] = 45; }
        else if (--holdFrames[i] <= 0) holdDb[i] = jmax (levelDb[i], holdDb[i] - 0.8f);
    }
    const float dmg = m.processLevel.load (std::memory_order_relaxed);
    damage += (dmg - damage) * 0.25f;
    repaint();
}

void LevelMeters::drawBar (Graphics& g, Rectangle<float> r, float norm, float holdNorm, bool isDamage) const
{
    const float seg = 3.0f, gap = 1.0f;
    const int n = (int) ((r.getHeight() + gap) / (seg + gap));
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) (i + 1) / (float) n;
        const float y = r.getBottom() - (float) (i + 1) * (seg + gap) + gap;
        Colour c;
        if (isDamage)       c = col::violet.interpolatedWith (col::magenta, t);
        else if (t > 0.93f) c = col::hot;
        else if (t > 0.78f) c = col::amber;
        else                c = col::acid;
        const bool lit = t <= norm + 1.0e-4f;
        const bool hold = ! isDamage && std::abs (t - holdNorm) < 0.5f / (float) n;
        g.setColour (lit || hold ? c : col::off.withAlpha (0.8f));
        g.fillRect (r.getX(), y, r.getWidth(), seg);
    }
}

void LevelMeters::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto labels = r.removeFromBottom (13.0f);
    auto top = r.removeFromTop (12.0f);

    const auto toNorm = [] (float db) { return jlimit (0.0f, 1.0f, (db + 60.0f) / 63.0f); };   // -60 .. +3 dB
    const float bw = (r.getWidth() - 16.0f) / 5.0f;
    float x = r.getX();
    for (int i = 0; i < 4; ++i)
    {
        drawBar (g, { x, r.getY(), bw, r.getHeight() }, toNorm (levelDb[i]), toNorm (holdDb[i]), false);
        x += bw + (i == 1 ? 6.0f : 2.0f);
        if (i == 3) x += 4.0f;
    }
    drawBar (g, { x, r.getY(), bw, r.getHeight() }, jlimit (0.0f, 1.0f, damage), 0.0f, true);

    g.setFont (mono (8.5f));
    g.setColour (col::textDim);
    g.drawText ("IN",  Rectangle<float> (r.getX(), labels.getY(), bw * 2.0f + 2.0f, 13.0f), Justification::centred, false);
    g.drawText ("OUT", Rectangle<float> (r.getX() + bw * 2.0f + 8.0f, labels.getY(), bw * 2.0f + 2.0f, 13.0f), Justification::centred, false);
    g.setColour (col::magenta);
    g.drawText ("DMG", Rectangle<float> (r.getRight() - 18.0f, labels.getY(), 18.0f, 13.0f), Justification::centredRight, false);

    const float outDb = jmax (holdDb[2], holdDb[3]);
    g.setFont (mono (9.5f));
    g.setColour (outDb > -0.5f ? col::hot : col::ice);
    g.drawText (outDb <= -89.0f ? String ("-inf") : String (outDb, 1), top, Justification::centred, false);
}

// =============================================================================
BitLadder::BitLadder (CorrottiBitcrushProcessor& p) : proc (p)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (20);
}

void BitLadder::timerCallback()
{
    auto& m = proc.getMeters();
    const float b = m.effectiveBits.load (std::memory_order_relaxed);
    const float r = m.effectiveRate.load (std::memory_order_relaxed);
    if (std::abs (b - bits) > 1.0e-3f || std::abs (r - rate) > 0.5f)
    {
        bits = b; rate = r;
        repaint();
    }
}

void BitLadder::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const double host = proc.getCurrentSampleRate();

    auto row = r.removeFromTop (14.0f);
    g.setFont (mono (10.0f));
    g.setColour (col::textDim);
    g.drawText ("BIT DEPTH", row, Justification::centredLeft, false);
    g.setColour (col::acid);
    g.drawText (bits >= 31.95f ? String ("32 (FULL)") : String (bits, 1), row, Justification::centredRight, false);

    r.removeFromTop (3.0f);
    const float cw = (r.getWidth() - 15.0f) / 16.0f;
    const float ch = 11.0f;
    for (int i = 0; i < 32; ++i)
    {
        const int rowIdx = i / 16, colIdx = i % 16;
        const auto cell = Rectangle<float> (r.getX() + (float) colIdx * (cw + 1.0f), r.getY() + (float) rowIdx * (ch + 3.0f), cw, ch);
        const float lit = jlimit (0.0f, 1.0f, bits - (float) i);
        const auto c = col::acid.interpolatedWith (col::violet, (float) i / 31.0f);
        g.setColour (col::off);
        g.fillRect (cell);
        if (lit > 0.0f)
        {
            g.setColour (c.withAlpha (0.25f + 0.75f * lit));
            g.fillRect (cell);
        }
    }
    r.removeFromTop (ch * 2.0f + 10.0f);

    row = r.removeFromTop (14.0f);
    g.setColour (col::textDim);
    g.drawText ("SAMPLE RATE", row, Justification::centredLeft, false);
    g.setColour (col::cyan);
    g.drawText (rate >= (float) host * 0.999f ? "FULL " + String (host / 1000.0, 1) + "k"
                                              : String (roundToInt (rate)) + " Hz",
                row, Justification::centredRight, false);

    r.removeFromTop (3.0f);
    const auto bar = r.removeFromTop (8.0f);
    const float norm = jlimit (0.0f, 1.0f, (float) (std::log (jmax (20.0f, rate) / 20.0) / std::log (jmax (40.0, host) / 20.0)));
    const int cells = 34;
    const float bw = (bar.getWidth() - (float) (cells - 1)) / (float) cells;
    for (int i = 0; i < cells; ++i)
    {
        const bool lit = ((float) i + 0.5f) / (float) cells <= norm;
        g.setColour (lit ? col::cyan.interpolatedWith (col::violet, (float) i / (float) cells) : col::off);
        g.fillRect (bar.getX() + (float) i * (bw + 1.0f), bar.getY(), bw, bar.getHeight());
    }
}

// =============================================================================
DriveCurveView::DriveCurveView (CorrottiBitcrushProcessor& p) : proc (p)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (15);
}

void DriveCurveView::timerCallback()
{
    const float d = proc.getParamValue (pDrive);
    const int m = roundToInt (proc.getParamValue (pDriveMode));
    if (std::abs (d - lastDrive) > 0.01f || m != lastMode)
    {
        lastDrive = d; lastMode = m;
        repaint();
    }
}

void DriveCurveView::paint (Graphics& g)
{
    const auto d = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (Colour (0xd8060414));
    g.fillRect (d);
    dottedGrid (g, d, 4, 4);

    g.setColour (col::ice.withAlpha (0.18f));
    g.drawLine (d.getX(), d.getBottom(), d.getRight(), d.getY(), 1.0f);

    const float gain = dsp::dbToGain (jmax (0.0f, lastDrive));
    Path p;
    for (int i = 0; i <= 140; ++i)
    {
        const float x = -1.0f + 2.0f * (float) i / 140.0f;
        const float y = jlimit (-1.25f, 1.25f, dsp::saturate (x, lastMode, gain)) / 1.25f;
        const float px = d.getX() + (float) i / 140.0f * d.getWidth();
        const float py = d.getCentreY() - y * (d.getHeight() * 0.5f - 2.0f);
        if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
    }
    g.setColour (col::magenta.withAlpha (0.22f));
    g.strokePath (p, PathStrokeType (4.0f));
    g.setColour (col::magenta);
    g.strokePath (p, PathStrokeType (1.5f));

    g.setFont (mono (9.0f));
    g.setColour (col::textDim);
    g.drawText ("TRANSFER", d.reduced (4.0f, 2.0f), Justification::topLeft, false);
    g.setColour (col::edgeDim);
    g.drawRect (d, 1.0f);
}

// =============================================================================
GlitchActivity::GlitchActivity (CorrottiBitcrushProcessor& p) : proc (p)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (20);
}

void GlitchActivity::timerCallback()
{
    auto& m = proc.getMeters();
    type = m.glitchType.load (std::memory_order_relaxed);
    frozen = m.freezeActive.load (std::memory_order_relaxed) != 0;
    if (type != 0 && type != lastType) flash = 6;
    lastType = type;
    if (flash > 0) --flash;
    history[(size_t) histPos] = frozen ? -1 : type;
    histPos = (histPos + 1) % (int) history.size();
    repaint();
}

void GlitchActivity::paint (Graphics& g)
{
    static const char* names[] = { "IDLE", "STUTTER", "PITCH", "SAMPLE HOLD", "CORRUPT",
                                   "REVERSE", "GATE", "TAPE STOP", "CRUSH JUMP" };
    const Colour typeCol[] = { col::off, col::acid, col::cyan, col::amber, col::hot,
                               col::violet, col::ice, col::magenta, col::acid };

    auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xd8060414));
    g.fillRect (r);
    g.setColour (col::edgeDim);
    g.drawRect (r, 1.0f);
    r = r.reduced (6.0f, 4.0f);

    auto head = r.removeFromTop (14.0f);
    g.setFont (mono (10.0f));
    g.setColour (col::textDim);
    g.drawText ("EVENT", head, Justification::centredLeft, false);
    const String name = frozen ? String ("FREEZE") : String (names[jlimit (0, 8, type)]);
    const auto c = frozen ? col::cyan : typeCol[jlimit (0, 8, type)];
    g.setFont (mono (11.5f));
    g.setColour (flash > 0 ? Colours::white : (type == 0 && ! frozen ? col::textDim : c));
    g.drawText (name, head, Justification::centredRight, false);

    // event history as pixel cells (newest on the right)
    r.removeFromTop (4.0f);
    const int n = (int) history.size();
    const float cw = (r.getWidth() - (float) (n - 1)) / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const int v = history[(size_t) ((histPos + i) % n)];
        g.setColour (v < 0 ? col::cyan : (v == 0 ? col::off : typeCol[jlimit (0, 8, v)]));
        g.fillRect (r.getX() + (float) i * (cw + 1.0f), r.getY(), cw, jmin (10.0f, r.getHeight()));
    }
}

// =============================================================================
LfoTrace::LfoTrace (CorrottiBitcrushProcessor& p, int i) : proc (p), index (i)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void LfoTrace::timerCallback()
{
    trace[(size_t) pos] = proc.getMeters().lfoValue[index].load (std::memory_order_relaxed);
    pos = (pos + 1) % (int) trace.size();
    repaint();
}

void LfoTrace::paint (Graphics& g)
{
    const auto d = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (Colour (0xd8060414));
    g.fillRect (d);
    dottedGrid (g, d, 6, 2);

    const int n = (int) trace.size();
    Path p;
    for (int i = 0; i < n; ++i)
    {
        const float v = trace[(size_t) ((pos + i) % n)];
        const float x = d.getX() + d.getWidth() * (float) i / (float) (n - 1);
        const float y = d.getCentreY() - v * (d.getHeight() * 0.5f - 3.0f);
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (col::cyan.withAlpha (0.2f));
    g.strokePath (p, PathStrokeType (3.5f));
    g.setColour (col::cyan);
    g.strokePath (p, PathStrokeType (1.3f));

    const float last = trace[(size_t) ((pos + n - 1) % n)];
    g.setColour (col::acid);
    g.fillRect (Rectangle<float> (5.0f, 5.0f).withCentre ({ d.getRight() - 4.0f, d.getCentreY() - last * (d.getHeight() * 0.5f - 3.0f) }));
    g.setColour (col::edgeDim);
    g.drawRect (d, 1.0f);
}

} // namespace corrotti::ui
