// =============================================================================
//  CORROTTI BITCRUSH - plug-in harness (CMake option CORROTTI_BUILD_HARNESS)
//  Drives the real processor + editor without a host:
//   - every factory preset processed with audio (finite, guard respected)
//   - state save / restore round trip
//   - randomize + undo / redo
//   - editor open / resize / close cycles
//   - PNG screenshots of the GUI with live signal: <outdir>/gui_*.png
// =============================================================================
#include "../Source/plugin/PluginEditor.h"
#include "../Source/plugin/PluginProcessor.h"

#include <cstdio>

using namespace juce;
using namespace corrotti;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } } while (0)

static void pump (int ms) { MessageManager::getInstance()->runDispatchLoopUntil (ms); }

struct SignalGen
{
    double sr = 48000.0, t = 0.0;
    void fill (AudioBuffer<float>& b)
    {
        for (int n = 0; n < b.getNumSamples(); ++n)
        {
            const double beat = std::fmod (t, 0.5);
            const double kick = std::exp (-beat * 18.0) * std::sin (MathConstants<double>::twoPi * (50.0 + 90.0 * std::exp (-beat * 30.0)) * beat);
            const double lead = 0.28 * (std::sin (MathConstants<double>::twoPi * 220.0 * t) + 0.5 * std::sin (MathConstants<double>::twoPi * 330.0 * t + 0.3))
                                * (0.6 + 0.4 * std::sin (MathConstants<double>::twoPi * 0.5 * t));
            const float l = (float) (0.55 * kick + lead), r = (float) (0.55 * kick + lead * 0.8);
            b.setSample (0, n, l);
            b.setSample (1, n, r);
            t += 1.0 / sr;
        }
    }
};

static bool processSeconds (CorrottiBitcrushProcessor& p, SignalGen& gen, double seconds, float& peakOut, int pumpEvery = 0)
{
    AudioBuffer<float> buf (2, 480);
    MidiBuffer midi;
    const int blocks = (int) (seconds * gen.sr / 480.0);
    bool finite = true;
    for (int i = 0; i < blocks; ++i)
    {
        gen.fill (buf);
        p.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c)
            for (int n = 0; n < buf.getNumSamples(); ++n)
            {
                const float v = buf.getSample (c, n);
                finite = finite && std::isfinite (v);
                peakOut = jmax (peakOut, std::abs (v));
            }
        if (pumpEvery > 0 && i % pumpEvery == 0)
            pump (10);
    }
    return finite;
}

static void snapshot (AudioProcessorEditor& ed, const File& file, float scale = 1.0f)
{
    const auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, scale);
    file.deleteFile();
    FileOutputStream out (file);
    PNGImageFormat().writeImageToStream (img, out);
    std::printf ("  wrote %s (%dx%d)\n", file.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    const File outDir (argc > 1 ? String (argv[1]) : File::getCurrentWorkingDirectory().getFullPathName());
    outDir.createDirectory();

    auto proc = std::make_unique<CorrottiBitcrushProcessor>();
    proc->setPlayConfigDetails (2, 2, 48000.0, 480);
    proc->prepareToPlay (48000.0, 480);
    SignalGen gen;

    std::printf ("[processor]\n  %d parameters, latency %d samples\n", (int) proc->getParameters().size(), proc->getLatencySamples());
    CHECK (proc->getParameters().size() == kNumParams, "parameter count");

    // ------------------------------------------------------------------ presets
    std::printf ("[presets] loading and processing every factory preset\n");
    proc->presets.rescan();
    const int numPresets = (int) proc->presets.getEntries().size();
    float worst = 0.0f;
    for (int i = 0; i < numPresets; ++i)
    {
        CHECK (proc->presets.loadPreset (i), "load preset %d", i);
        float pk = 0.0f;
        const bool ok = processSeconds (*proc, gen, 0.4, pk);
        CHECK (ok, "non-finite output with preset '%s'", proc->presets.getCurrentName().toRawUTF8());
        CHECK (pk <= 1.0001f, "preset '%s' exceeded 0 dBFS (%f)", proc->presets.getCurrentName().toRawUTF8(), pk);
        worst = jmax (worst, pk);
    }
    std::printf ("  %d presets ok, worst peak %.3f\n", numPresets, worst);

    // ------------------------------------------------------------------ state
    std::printf ("[state] save / restore round trip\n");
    {
        proc->presets.loadPreset (7);
        proc->getParam (pBits).setValueNotifyingHost (proc->getParam (pBits).convertTo0to1 (5.5f));
        MemoryBlock mb;
        proc->getStateInformation (mb);
        auto other = std::make_unique<CorrottiBitcrushProcessor>();
        other->setStateInformation (mb.getData(), (int) mb.getSize());
        int diffs = 0;
        for (int i = 0; i < kNumParams; ++i)
            if (std::abs (other->getParamValue (i) - proc->getParamValue (i)) > 1.0e-4f * jmax (1.0f, std::abs (proc->getParamValue (i))))
                ++diffs;
        CHECK (diffs == 0, "%d parameters differ after state restore", diffs);
        pump (50);
        CHECK (other->presets.getCurrentName() == proc->presets.getCurrentName(), "preset name not restored");
        CHECK (other->presets.isModified(), "modified flag not restored");
        std::printf ("  restored preset '%s' (modified=%d), %d differences\n",
                     other->presets.getCurrentName().toRawUTF8(), (int) other->presets.isModified(), diffs);
    }

    // ------------------------------------------------------------------ randomize + undo
    std::printf ("[randomize / undo]\n");
    {
        proc->presets.loadPreset (0);
        pump (200);
        float before[kNumParams];
        for (int i = 0; i < kNumParams; ++i) before[i] = proc->getParamValue (i);
        proc->getParam (pRandAmount).setValueNotifyingHost (1.0f);
        pump (200);
        for (int i = 0; i < kNumParams; ++i) before[i] = proc->getParamValue (i);
        proc->randomize();
        pump (300);
        int changed = 0;
        for (int i = 0; i < kNumParams; ++i) if (proc->getParamValue (i) != before[i]) ++changed;
        float pk = 0.0f;
        CHECK (processSeconds (*proc, gen, 0.5, pk), "randomized patch produced non-finite output");
        CHECK (proc->undoManager.canUndo(), "randomize is not undoable");
        proc->undoManager.undo();
        pump (300);
        int restored = 0;
        for (int i = 0; i < kNumParams; ++i) if (std::abs (proc->getParamValue (i) - before[i]) < 1.0e-4f * jmax (1.0f, std::abs (before[i]))) ++restored;
        std::printf ("  randomize changed %d params, undo restored %d/%d\n", changed, restored, (int) kNumParams);
        CHECK (changed > 10, "randomize changed too little");
        CHECK (restored == kNumParams, "undo did not restore every parameter");
        proc->undoManager.redo();
        pump (300);
        int again = 0;
        for (int i = 0; i < kNumParams; ++i) if (proc->getParamValue (i) != before[i]) ++again;
        CHECK (again == changed, "redo mismatch (%d vs %d)", again, changed);
    }

    // ------------------------------------------------------------------ editor
    std::printf ("[editor]\n");
    for (int cycle = 0; cycle < 3; ++cycle)
    {
        std::unique_ptr<AudioProcessorEditor> ed (proc->createEditorIfNeeded());
        ed->setSize (700, 700);
        pump (30);
        ed->setSize (1300, 1300);
        pump (30);
    }
    std::printf ("  3 open/resize/close cycles ok\n");

    struct Shot { const char* preset; int tab; const char* file; };
    const Shot shots[] = {
        { "Arcade Cabinet 87", 0, "gui_main_glitch.png" },
        { "Coin Blip SFX",     1, "gui_modulation.png" },
        { "Sugar Crush Vocal", 2, "gui_stereo_engine.png" },
    };

    for (const auto& s : shots)
    {
        const auto& entries = proc->presets.getEntries();
        int idx = 1;
        for (int i = 0; i < (int) entries.size(); ++i)
            if (entries[(size_t) i].name == s.preset) idx = i;
        proc->presets.loadPreset (idx);
        proc->getParam (pGStutter).setValueNotifyingHost (proc->getParam (pGStutter).convertTo0to1 (40.0f));
        proc->editorTab = s.tab;

        std::unique_ptr<AudioProcessorEditor> ed (proc->createEditorIfNeeded());
        ed->setSize (1024, 1024);
        float pk = 0.0f;
        processSeconds (*proc, gen, 1.6, pk, 3);   // let meters / scope / traces fill
        pump (100);
        snapshot (*ed, outDir.getChildFile (s.file));
    }

    // scaled editor (aspect-locked resize)
    {
        proc->editorTab = 0;
        std::unique_ptr<AudioProcessorEditor> ed (proc->createEditorIfNeeded());
        ed->setSize (640, 640);
        float pk = 0.0f;
        processSeconds (*proc, gen, 0.6, pk, 3);
        pump (50);
        snapshot (*ed, outDir.getChildFile ("gui_scaled_640.png"));
    }

    proc->releaseResources();
    proc.reset();
    std::printf ("\n%s (%d failures)\n", failures == 0 ? "HARNESS PASSED" : "HARNESS FAILED", failures);
    return failures == 0 ? 0 : 1;
}
