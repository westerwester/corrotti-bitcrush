// =============================================================================
//  CORROTTI BITCRUSH - Pages.cpp
//  All coordinates are design pixels inside the 996 x 212 page area.
// =============================================================================
#include "Pages.h"

namespace corrotti::ui
{
using namespace juce;

namespace
{
    void sectionLabel (Graphics& g, const String& t, Rectangle<float> r, Colour c = col::text)
    {
        g.setColour (col::acid);
        g.fillRect (r.getX(), r.getCentreY() - 2.5f, 5.0f, 5.0f);
        g.setFont (mono (11.0f).withExtraKerningFactor (0.12f));
        g.setColour (c);
        g.drawText (t, r.withTrimmedLeft (10.0f), Justification::centredLeft, false);
    }

    void hint (Graphics& g, const String& t, Rectangle<float> r)
    {
        g.setFont (mono (10.0f, false));
        g.setColour (col::textDim);
        g.drawFittedText (t, r.toNearestInt(), Justification::topLeft, 4, 1.0f);
    }
}

// =============================================================================
GlitchPage::GlitchPage (CorrottiBitcrushProcessor& p)
{
    struct K { int pid; const char* label; };
    const K knobs[] = { { pGRandom, "GLITCH" }, { pGStutter, "STUTTER" }, { pGHold, "S&H" }, { pGFlip, "BIT FLIP" },
                        { pGPitch, "PITCH" }, { pGCorrupt, "CORRUPT" }, { pGNoise, "NOISE" }, { pRandAmount, "RND AMT" } };
    for (int i = 0; i < 8; ++i)
        items.place<PixelKnob> (*this, { 8 + i * 96, 8, 94, 116 }, p, knobs[i].pid, knobs[i].label);

    items.place<GlitchActivity> (*this, { 12, 136, 758, 60 }, p);

    items.place<ParamChip> (*this, { 792, 28, 66, 24 }, p, pGSync, "SYNC");
    items.place<ChoiceBox> (*this, { 864, 28, 122, 24 }, p, pGDiv);
    items.place<PixelKnob> (*this, { 790, 62, 96, 112 }, p, pGTime, "FREE TIME");
    items.place<PixelKnob> (*this, { 890, 62, 96, 112 }, p, pFreezeLen, "FRZ LEN");
}

void GlitchPage::paint (Graphics& g)
{
    sectionLabel (g, "GRID", { 792.0f, 6.0f, 190.0f, 16.0f });
    g.setColour (col::edgeDim.withAlpha (0.5f));
    g.fillRect (780.0f, 10.0f, 1.0f, 190.0f);
    hint (g, "FREEZE: pulsante in alto a destra", { 792.0f, 180.0f, 196.0f, 24.0f });
}

// =============================================================================
LfoBlock::LfoBlock (CorrottiBitcrushProcessor& p, int i) : proc (p), index (i)
{
    const int base = i == 0 ? pL1Rate : pL2Rate;   // rate, sync, div, wave, depth
    items.place<SegmentSelector> (*this, { 70, 0, 248, 24 }, p, base + 3,
                                  StringArray { "SIN", "TRI", "SQR", "SAW", "RND" }, false, SegmentSelector::Icons::waves);
    rate = &items.place<PixelKnob> (*this, { 0, 30, 96, 114 }, p, base + 0, "RATE");
    items.place<PixelKnob> (*this, { 98, 30, 96, 114 }, p, base + 4, "DEPTH");
    items.place<ParamChip> (*this, { 204, 38, 114, 24 }, p, base + 1, "BPM SYNC");
    division = &items.place<ChoiceBox> (*this, { 204, 70, 114, 24 }, p, base + 2);
    items.place<LfoTrace> (*this, { 0, 150, 318, 48 }, p, i);
    startTimerHz (8);
}

void LfoBlock::timerCallback()
{
    const bool sync = proc.getParamValue ((index == 0 ? pL1Rate : pL2Rate) + 1) >= 0.5f;
    rate->setAlpha (sync ? 0.35f : 1.0f);
    division->setAlpha (sync ? 1.0f : 0.45f);
}

void LfoBlock::paint (Graphics& g)
{
    sectionLabel (g, "LFO " + String (index + 1), { 0.0f, 4.0f, 70.0f, 16.0f });
    hint (g, "FREE: RATE in Hz\nSYNC: divisione\ndel BPM", { 206.0f, 100.0f, 112.0f, 46.0f });
}

// =============================================================================
ModMatrix::ModMatrix (CorrottiBitcrushProcessor& p)
{
    for (int d = 0; d < kNumModDest; ++d)
    {
        const int y = 28 + d * 29;
        items.place<MatrixSlider> (*this, { 88, y, 112, 24 }, p, pM1Bits + d);
        items.place<MatrixSlider> (*this, { 206, y, 112, 24 }, p, pM2Bits + d);
    }
}

void ModMatrix::paint (Graphics& g)
{
    sectionLabel (g, "MOD MATRIX", { 0.0f, 4.0f, 90.0f, 16.0f });
    g.setFont (mono (10.0f));
    g.setColour (col::cyan);
    g.drawText ("LFO 1", Rectangle<float> (88.0f, 6.0f, 112.0f, 14.0f), Justification::centred, false);
    g.drawText ("LFO 2", Rectangle<float> (206.0f, 6.0f, 112.0f, 14.0f), Justification::centred, false);

    const char* dest[] = { "BITS", "RATE", "PRE CUT", "POST CUT", "DRIVE", "JITTER" };
    g.setFont (mono (10.5f));
    for (int d = 0; d < kNumModDest; ++d)
    {
        const float y = 28.0f + (float) d * 29.0f;
        g.setColour (col::textDim);
        g.drawText (dest[d], Rectangle<float> (0.0f, y, 84.0f, 24.0f), Justification::centredLeft, false);
    }
}

ModPage::ModPage (CorrottiBitcrushProcessor& p)
{
    items.place<LfoBlock>  (*this, { 10, 6, 318, 200 }, p, 0);
    items.place<LfoBlock>  (*this, { 340, 6, 318, 200 }, p, 1);
    items.place<ModMatrix> (*this, { 670, 6, 318, 200 }, p);
}

// =============================================================================
StereoEnginePage::StereoEnginePage (CorrottiBitcrushProcessor& p) : proc (p)
{
    items.place<SegmentSelector> (*this, { 12, 30, 168, 28 }, p, pStereoMode, StringArray { "L / R", "MID/SIDE" });
    items.place<ParamChip>       (*this, { 12, 66, 168, 28 }, p, pLink, "STEREO LINK");
    items.place<PixelKnob>       (*this, { 196, 18, 104, 122 }, p, pWidth, "WIDTH");
    items.place<PixelKnob>       (*this, { 304, 18, 104, 122 }, p, pOffset, "CH OFFSET");

    items.place<SegmentSelector> (*this, { 546, 46, 220, 28 }, p, pOversampling, StringArray { "1x", "2x", "4x", "8x" });
    items.place<ParamChip>       (*this, { 546, 84, 220, 28 }, p, pGuard, "CLIP GUARD");
    startTimerHz (4);
}

void StereoEnginePage::paint (Graphics& g)
{
    sectionLabel (g, "STEREO", { 12.0f, 6.0f, 200.0f, 16.0f });
    hint (g, "L/R: due canali  |  M/S: Mid e Side elaborati separatamente.\n"
             "LINK OFF = clock, jitter e glitch indipendenti per canale.\n"
             "CH OFFSET sfasa clock di campionamento e LFO tra i canali.",
          { 12.0f, 146.0f, 500.0f, 56.0f });

    g.setColour (col::edgeDim.withAlpha (0.5f));
    g.fillRect (530.0f, 10.0f, 1.0f, 190.0f);

    sectionLabel (g, "ENGINE", { 546.0f, 6.0f, 200.0f, 16.0f });
    g.setFont (mono (10.0f));
    g.setColour (col::textDim);
    g.drawText ("OVERSAMPLING", Rectangle<float> (546.0f, 28.0f, 220.0f, 14.0f), Justification::centredLeft, false);
    hint (g, "Drive, decimatore e quantizzatore girano\nin oversampling (FIR half-band).\n"
             "Latenza costante: dry/wet sempre allineati.",
          { 546.0f, 122.0f, 228.0f, 70.0f });

    // live info box
    const auto box = infoArea.toFloat();
    g.setColour (Colour (0xd8060414));
    g.fillRect (box);
    g.setColour (col::edgeDim);
    g.drawRect (box, 1.0f);

    const double sr = proc.getCurrentSampleRate();
    const int lat = proc.getLatency();
    const float ag = proc.getMeters().autoGainDb.load (std::memory_order_relaxed);
    const bool autoOn = proc.getParamValue (pAutoGain) >= 0.5f;

    struct Row { String k, v; Colour c; };
    const Row rows[] = {
        { "HOST SR",   String (sr / 1000.0, 1) + " kHz", col::ice },
        { "TEMPO",     String (proc.getHostBpm(), 1) + (proc.isHostPlaying() ? " PLAY" : " STOP"),
                       proc.isHostPlaying() ? col::acid : col::ice },
        { "LATENCY",   String (lat) + " smp", col::ice },
        { "",          String (1000.0 * lat / jmax (1.0, sr), 2) + " ms", col::textDim },
        { "AUTO GAIN", autoOn ? ((ag >= 0 ? "+" : "") + String (ag, 1) + " dB") : String ("OFF"),
                       autoOn ? col::cyan : col::textDim },
        { "ENGINE",    "64-bit Q", col::violet },
    };

    float y = box.getY() + 8.0f;
    for (const auto& r : rows)
    {
        g.setFont (mono (10.0f));
        g.setColour (col::textDim);
        g.drawText (r.k, Rectangle<float> (box.getX() + 8.0f, y, 90.0f, 16.0f), Justification::centredLeft, false);
        g.setFont (mono (11.0f));
        g.setColour (r.c);
        g.drawText (r.v, Rectangle<float> (box.getX() + 80.0f, y, box.getWidth() - 88.0f, 16.0f), Justification::centredRight, false);
        y += 26.0f;
    }
}

} // namespace corrotti::ui
