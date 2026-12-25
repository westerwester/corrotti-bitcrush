// =============================================================================
//  CORROTTI BITCRUSH - PluginEditor.cpp
// =============================================================================
#include "PluginEditor.h"

#include "../gui/Displays.h"
#include "../gui/Pages.h"
#include "../gui/PresetBar.h"
#include "../gui/Widgets.h"

#include <CorrottiAssets.h>

using namespace juce;
using namespace corrotti;
using namespace corrotti::ui;

// =============================================================================
//  Design-space layout (pixels on the 1024 x 1024 artwork).
//  The ghost's face (x 380-720, y 150-520) and the "Why you can see me?"
//  handwriting (x 20-240, y 240-350) are intentionally left uncovered.
// =============================================================================
namespace layout
{
    const Rectangle<float> scope     { 14.0f,  66.0f, 280.0f, 168.0f };
    const Rectangle<float> crush     { 14.0f, 356.0f, 280.0f, 404.0f };
    const Rectangle<float> drive     { 730.0f, 66.0f, 280.0f, 176.0f };
    const Rectangle<float> preFilt   { 730.0f, 250.0f, 280.0f, 150.0f };
    const Rectangle<float> postFilt  { 730.0f, 408.0f, 280.0f, 150.0f };
    const Rectangle<float> output    { 730.0f, 566.0f, 280.0f, 194.0f };
    const Rectangle<float> bottom    { 14.0f, 770.0f, 996.0f, 240.0f };
    const Rectangle<int>   pages     { 14, 800, 996, 210 };
}

// =============================================================================
class CorrottiBitcrushEditor::MainView final : public Component, private Timer
{
public:
    explicit MainView (CorrottiBitcrushProcessor& p) : proc (p)
    {
        artwork = ImageCache::getFromMemory (CorrottiAssets::background_jpg, CorrottiAssets::background_jpgSize);
        setOpaque (true);

        // ------------------------------------------------------------ top bar
        items.place<PresetBar> (*this, { 312, 12, 388, 32 }, p);

        auto& undo = items.place<TextButton> (*this, { 712, 12, 52, 32 }, "UNDO");
        auto& redo = items.place<TextButton> (*this, { 768, 12, 52, 32 }, "REDO");
        undo.setTooltip ("Annulla l'ultima modifica");
        redo.setTooltip ("Ripristina la modifica annullata");
        undo.onClick = [this] { proc.undoManager.undo(); };
        redo.onClick = [this] { proc.undoManager.redo(); };
        undoButton = &undo;
        redoButton = &redo;

        auto& rnd = items.place<TextButton> (*this, { 828, 12, 96, 32 }, "RANDOMIZE");
        rnd.setTooltip ("RANDOMIZE\nGenera una combinazione casuale ma musicale.\n"
                        "Quanto si allontana dal suono attuale dipende da RND AMT (pagina GLITCH).\n"
                        "Mix, Output, Oversampling e Clip Guard non vengono toccati. Annullabile con UNDO.");
        rnd.onClick = [this] { proc.randomize(); };

        items.place<ParamChip> (*this, { 930, 12, 80, 32 }, p, pFreeze, "FREEZE", "freeze");

        // ------------------------------------------------------------ SCOPE
        items.place<ScopeDisplay> (*this, { 24, 92, 262, 134 }, p);

        // ------------------------------------------------------------ CRUSH
        items.place<PixelKnob> (*this, { 22, 382, 130, 132 }, p, pBits, "BIT DEPTH");
        items.place<PixelKnob> (*this, { 156, 382, 130, 132 }, p, pRate, "SAMPLE RATE");
        items.place<ParamChip> (*this, { 24, 520, 64, 22 }, p, pBitSnap, "SNAP");
        items.place<ParamChip> (*this, { 92, 520, 54, 22 }, p, pAntiAlias, "AA");
        items.place<SegmentSelector> (*this, { 150, 520, 134, 22 }, p, pDsMode, StringArray { "CLASSIC", "AGGRO" });
        items.place<ChoiceBox> (*this, { 92, 550, 192, 24 }, p, pQMode);
        items.place<ChoiceBox> (*this, { 92, 580, 192, 24 }, p, pDither);
        items.place<SegmentSelector> (*this, { 92, 610, 192, 24 }, p, pInterp, StringArray { "HOLD", "LINEAR", "CUBIC" });
        items.place<PixelKnob> (*this, { 18, 642, 88, 114 }, p, pJitter, "JITTER");
        items.place<BitLadder> (*this, { 114, 650, 170, 100 }, p);

        // ------------------------------------------------------------ DRIVE
        items.place<PixelKnob> (*this, { 738, 92, 122, 142 }, p, pDrive, "DRIVE");
        items.place<ChoiceBox> (*this, { 866, 108, 134, 24 }, p, pDriveMode);
        items.place<DriveCurveView> (*this, { 866, 138, 134, 96 }, p);

        // ------------------------------------------------------------ FILTERS
        for (int f = 0; f < 2; ++f)
        {
            const int y   = f == 0 ? 250 : 408;
            const int on  = f == 0 ? pPreOn : pPostOn;
            const int cut = f == 0 ? pPreCut : pPostCut;
            const int res = f == 0 ? pPreRes : pPostRes;
            const int typ = f == 0 ? pPreType : pPostType;
            items.place<ParamChip> (*this, { 950, y + 4, 52, 18 }, p, on, "ON");
            filterControls[f][0] = &items.place<PixelKnob> (*this, { 738, y + 26, 96, 120 }, p, cut, "CUTOFF");
            filterControls[f][1] = &items.place<PixelKnob> (*this, { 834, y + 26, 96, 120 }, p, res, "RESO");
            filterControls[f][2] = &items.place<SegmentSelector> (*this, { 936, y + 32, 66, 108 }, p, typ,
                                                                   StringArray { "LP", "HP", "BP" }, true,
                                                                   SegmentSelector::Icons::filters);
        }

        // ------------------------------------------------------------ OUTPUT
        items.place<ParamChip> (*this, { 944, 570, 58, 18 }, p, pAutoGain, "AUTO");
        items.place<PixelKnob> (*this, { 736, 594, 100, 82 }, p, pMix, "MIX");
        items.place<PixelKnob> (*this, { 834, 594, 100, 82 }, p, pOutput, "OUTPUT");
        items.place<PixelKnob> (*this, { 736, 676, 100, 82 }, p, pFeedback, "FEEDBACK");
        items.place<PixelKnob> (*this, { 834, 676, 100, 82 }, p, pFbTime, "FB TIME");
        items.place<LevelMeters> (*this, { 940, 596, 62, 158 }, p);

        // ------------------------------------------------------------ bottom tabs
        const char* tabNames[] = { "GLITCH", "MODULATION", "STEREO / ENGINE" };
        const Rectangle<int> tabBounds[] = { { 24, 774, 122, 22 }, { 150, 774, 140, 22 }, { 294, 774, 172, 22 } };
        for (int i = 0; i < 3; ++i)
        {
            auto& t = items.place<TextButton> (*this, tabBounds[i], tabNames[i]);
            t.getProperties().set ("style", "tab");
            t.setClickingTogglesState (true);
            t.setRadioGroupId (0xC0C0);
            t.onClick = [this, i] { showTab (i); };
            tabs[i] = &t;
        }
        pages[0] = &items.place<GlitchPage> (*this, layout::pages, p);
        pages[1] = &items.place<ModPage> (*this, layout::pages, p);
        pages[2] = &items.place<StereoEnginePage> (*this, layout::pages, p);
        showTab (jlimit (0, 2, proc.editorTab.load()));

        startTimerHz (8);
        timerCallback();
    }

    ~MainView() override { stopTimer(); }

    void paint (Graphics& g) override
    {
        const float scale = jlimit (0.25f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        if (cache.isNull() || std::abs (cacheScale - scale) > 0.01f)
            renderStatic (scale);
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.drawImage (cache, Rectangle<float> (0.0f, 0.0f, (float) kDesignSize, (float) kDesignSize));
    }

private:
    void showTab (int index)
    {
        for (int i = 0; i < 3; ++i)
        {
            tabs[i]->setToggleState (i == index, dontSendNotification);
            pages[i]->setVisible (i == index);
        }
        proc.editorTab = index;
    }

    void timerCallback() override
    {
        undoButton->setEnabled (proc.undoManager.canUndo());
        redoButton->setEnabled (proc.undoManager.canRedo());

        const bool on[2] = { proc.getParamValue (pPreOn) >= 0.5f, proc.getParamValue (pPostOn) >= 0.5f };
        for (int f = 0; f < 2; ++f)
            for (auto* c : filterControls[f])
                c->setAlpha (on[f] ? 1.0f : 0.45f);
    }

    // -------------------------------------------------------------------- static layer
    void renderStatic (float scale)
    {
        const int px = jlimit (256, 4096, roundToInt ((float) kDesignSize * scale));
        cache = Image (Image::RGB, px, px, true);
        Graphics g (cache);
        g.addTransform (AffineTransform::scale ((float) px / (float) kDesignSize));
        drawStatic (g);
        cacheScale = scale;
    }

    void drawLogo (Graphics& g)
    {
        const Rectangle<float> r { 18.0f, 3.0f, 290.0f, 34.0f };
        const auto big = mono (30.0f).withExtraKerningFactor (0.05f);

        // the word is drawn in horizontal bands, a few of them slipped sideways
        // like a corrupted scanline buffer (no strike bars, just displaced slices)
        struct Band { int y, h; float dx; Colour c; };
        const Band bands[] = { { 0, 15, 0.0f, col::ice }, { 15, 4, 6.0f, col::acid }, { 19, 6, 0.0f, col::ice },
                               { 25, 3, -4.0f, col::magenta }, { 28, 30, 0.0f, col::ice } };
        for (const auto& b : bands)
        {
            Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (Rectangle<int> (0, b.y, 320, b.h));
            drawGlitchText (g, "CORROTTI", r.translated (b.dx, 0.0f), big, Justification::centredLeft,
                            b.dx == 0.0f ? 2.2f : 0.0f, b.c);
        }

        g.setFont (mono (12.0f).withExtraKerningFactor (0.62f));
        g.setColour (col::acid);
        g.drawText ("BITCRUSH", Rectangle<float> (21.0f, 36.0f, 200.0f, 16.0f), Justification::centredLeft, false);

        // pixel debris
        Random rng (0xC0221);
        for (int i = 0; i < 26; ++i)
        {
            const float x = 186.0f + rng.nextFloat() * 110.0f, y = 10.0f + rng.nextFloat() * 36.0f;
            const float s = rng.nextBool() ? 3.0f : 4.0f;
            const Colour cs[] = { col::acid, col::violet, col::magenta, col::cyan };
            g.setColour (cs[rng.nextInt (4)].withAlpha (0.35f + 0.6f * rng.nextFloat() * (1.0f - (x - 186.0f) / 120.0f)));
            g.fillRect (x, y, s, s);
        }
    }

    static void fieldLabel (Graphics& g, const String& t, Rectangle<float> r)
    {
        g.setFont (mono (10.5f).withExtraKerningFactor (0.08f));
        g.setColour (col::textDim);
        g.drawText (t, r, Justification::centredLeft, false);
    }

    void drawStatic (Graphics& g)
    {
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.fillAll (col::ink);
        if (artwork.isValid())
            g.drawImage (artwork, Rectangle<float> (0.0f, 0.0f, (float) kDesignSize, (float) kDesignSize));

        // soft vignette keeps the panels readable while the ghost stays bright
        ColourGradient vignette (Colours::transparentBlack, 512.0f, 400.0f,
                                 Colours::black.withAlpha (0.55f), 512.0f, 1180.0f, true);
        g.setGradientFill (vignette);
        g.fillRect (0, 0, kDesignSize, kDesignSize);

        // top bar
        g.setColour (Colour (0xd6090620));
        g.fillRect (0, 0, kDesignSize, 56);
        g.setGradientFill (ColourGradient (col::acid, 0.0f, 0.0f, col::magenta, (float) kDesignSize, 0.0f, false));
        g.fillRect (0, 55, kDesignSize, 1);
        drawLogo (g);

        // panels
        drawPanel (g, layout::scope,    "SCOPE");
        drawPanel (g, layout::crush,    "CRUSH");
        drawPanel (g, layout::drive,    "DRIVE");
        drawPanel (g, layout::preFilt,  "PRE FILTER");
        drawPanel (g, layout::postFilt, "POST FILTER");
        drawPanel (g, layout::output,   "OUTPUT");
        drawPanel (g, layout::bottom,   {}, false);
        g.setColour (col::edgeDim.withAlpha (0.5f));
        g.fillRect (24.0f, 796.0f, 976.0f, 1.0f);

        fieldLabel (g, "QUANT",  { 26.0f, 550.0f, 64.0f, 24.0f });
        fieldLabel (g, "DITHER", { 26.0f, 580.0f, 64.0f, 24.0f });
        fieldLabel (g, "INTERP", { 26.0f, 610.0f, 64.0f, 24.0f });
        fieldLabel (g, "MODE",   { 868.0f, 90.0f, 130.0f, 16.0f });

        g.setFont (mono (9.5f, false).withExtraKerningFactor (0.1f));
        g.setColour (col::textDim);
        g.drawText ("CORROTTI AUDIO  -  v" + String (JucePlugin_VersionString) + "  -  VST3",
                    Rectangle<float> (600.0f, 776.0f, 398.0f, 18.0f), Justification::centredRight, false);

        // CRT scanlines over everything
        g.setColour (Colours::black.withAlpha (0.10f));
        for (int y = 0; y < kDesignSize; y += 3)
            g.fillRect (0, y, kDesignSize, 1);
    }

    CorrottiBitcrushProcessor& proc;
    ComponentOwner items;
    Image artwork, cache;
    float cacheScale = 0.0f;
    TextButton* tabs[3] {};
    Component* pages[3] {};
    Button* undoButton = nullptr;
    Button* redoButton = nullptr;
    Component* filterControls[2][3] {};
};

// =============================================================================
CorrottiBitcrushEditor::CorrottiBitcrushEditor (CorrottiBitcrushProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    view = std::make_unique<MainView> (p);
    addAndMakeVisible (*view);

    setResizable (true, true);
    setResizeLimits (512, 512, 1536, 1536);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (1.0);

    const int w = jlimit (512, 1536, p.editorWidth.load());
    setSize (w, w);
}

CorrottiBitcrushEditor::~CorrottiBitcrushEditor()
{
    setLookAndFeel (nullptr);
}

void CorrottiBitcrushEditor::paint (Graphics& g)
{
    g.fillAll (col::ink);
}

void CorrottiBitcrushEditor::resized()
{
    const float s = (float) getWidth() / (float) kDesignSize;
    view->setTransform (AffineTransform::scale (s));
    view->setBounds (0, 0, kDesignSize, kDesignSize);
    proc.editorWidth = getWidth();
}
