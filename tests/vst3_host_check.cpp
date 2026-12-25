// =============================================================================
//  CORROTTI BITCRUSH - VST3 host check (CMake option CORROTTI_BUILD_HOSTCHECK)
//  Loads the compiled .vst3 exactly like a DAW does (JUCE VST3 hosting code):
//  scan, instantiate, bus layouts, parameters, automation while processing,
//  state through the VST3 interfaces, editor open/close.
//  Usage: CorrottiHostCheck "path/to/CORROTTI BITCRUSH.vst3"
// =============================================================================
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <cstdio>

using namespace juce;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } } while (0)

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::printf ("usage: CorrottiHostCheck <plugin.vst3>\n"); return 2; }

    AudioPluginFormatManager formats;
    formats.addFormat (new VST3PluginFormat());
    auto* vst3 = formats.getFormat (0);

    OwnedArray<PluginDescription> found;
    vst3->findAllTypesForFile (found, String (CharPointer_UTF8 (argv[1])));
    std::printf ("[scan] %d plug-in(s) found\n", found.size());
    CHECK (found.size() == 1, "expected exactly one plug-in");
    if (found.isEmpty()) return 1;

    const auto& d = *found[0];
    std::printf ("  name '%s'  vendor '%s'  category '%s'  version %s  ins %d outs %d  instrument %d\n",
                 d.name.toRawUTF8(), d.manufacturerName.toRawUTF8(), d.category.toRawUTF8(), d.version.toRawUTF8(),
                 d.numInputChannels, d.numOutputChannels, (int) d.isInstrument);
    CHECK (d.name == "CORROTTI BITCRUSH" && ! d.isInstrument, "wrong descriptor");

    String err;
    auto inst = formats.createPluginInstance (d, 44100.0, 512, err);
    CHECK (inst != nullptr, "instantiation failed: %s", err.toRawUTF8());
    if (inst == nullptr) return 1;

    // ------------------------------------------------------------------ layouts
    AudioProcessor::BusesLayout stereo, mono;
    stereo.inputBuses.add (AudioChannelSet::stereo()); stereo.outputBuses.add (AudioChannelSet::stereo());
    mono.inputBuses.add (AudioChannelSet::mono());     mono.outputBuses.add (AudioChannelSet::mono());
    CHECK (inst->checkBusesLayoutSupported (stereo), "stereo layout refused");
    CHECK (inst->checkBusesLayoutSupported (mono), "mono layout refused");
    std::printf ("[layouts] stereo %s, mono %s\n", inst->checkBusesLayoutSupported (stereo) ? "ok" : "NO",
                 inst->checkBusesLayoutSupported (mono) ? "ok" : "NO");

    // ------------------------------------------------------------------ params
    auto params = inst->getParameters();
    std::printf ("[parameters] %d exposed to the host (incl. bypass)\n", params.size());
    CHECK (params.size() >= 65, "too few parameters");
    for (int i = 0; i < jmin (6, params.size()); ++i)
        std::printf ("  #%d %-16s = %s\n", i, params[i]->getName (32).toRawUTF8(), params[i]->getCurrentValueAsText().toRawUTF8());

    // ------------------------------------------------------------------ processing with automation
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        for (int bs : { 64, 512, 1024 })
        {
            inst->setPlayConfigDetails (2, 2, sr, bs);
            inst->prepareToPlay (sr, bs);
            AudioBuffer<float> buf (2, bs);
            MidiBuffer midi;
            Random rng (42);
            bool finite = true;
            float peak = 0.0f;
            double ph = 0.0;
            const int blocks = (int) (sr * 1.0 / bs);
            for (int b = 0; b < blocks; ++b)
            {
                for (int n = 0; n < bs; ++n)
                {
                    const float v = 0.6f * (float) std::sin (ph);
                    ph += MathConstants<double>::twoPi * 110.0 / sr;
                    buf.setSample (0, n, v);
                    buf.setSample (1, n, v * 0.9f);
                }
                if (b % 8 == 0)   // host automation of random parameters (bypass + clip guard stay as they are)
                    for (int k = 0; k < 4; ++k)
                    {
                        auto* p = params[rng.nextInt (params.size())];
                        if (p != inst->getBypassParameter() && p->getName (64) != "Clip Guard")
                            p->setValue (rng.nextFloat());
                    }
                inst->processBlock (buf, midi);
                for (int c = 0; c < 2; ++c)
                    for (int n = 0; n < bs; ++n)
                    {
                        const float v = buf.getSample (c, n);
                        finite = finite && std::isfinite (v);
                        peak = jmax (peak, std::abs (v));
                    }
            }
            CHECK (finite, "non-finite output at %g Hz / %d", sr, bs);
            CHECK (peak <= 1.0001f, "clip guard exceeded at %g Hz / %d (%f)", sr, bs, peak);
            std::printf ("[process] %6.0f Hz, block %4d: finite=%d peak=%.3f latency=%d\n", sr, bs, (int) finite, peak, inst->getLatencySamples());
            inst->releaseResources();
        }
    }

    // ------------------------------------------------------------------ state
    {
        MemoryBlock state;
        inst->getStateInformation (state);
        auto second = formats.createPluginInstance (d, 44100.0, 512, err);
        CHECK (second != nullptr, "second instance failed");
        if (second != nullptr)
        {
            second->setStateInformation (state.getData(), (int) state.getSize());
            MessageManager::getInstance()->runDispatchLoopUntil (200);
            // plugin-side truth: the state the restored instance reports must be identical
            MemoryBlock state2;
            second->getStateInformation (state2);
            // host-side cache: continuous parameters must match (choice/bool values are
            // quantised by the plug-in, so the host's raw automation value is not comparable)
            auto p2 = second->getParameters();
            int diffs = 0;
            for (int i = 0; i < jmin (params.size(), p2.size()); ++i)
                if (! params[i]->isDiscrete() && ! params[i]->isBoolean()
                    && std::abs (params[i]->getValue() - p2[i]->getValue()) > 1.0e-4f)
                    ++diffs;
            std::printf ("[state] %d bytes, identical after restore: %s, continuous-param differences: %d\n",
                         (int) state.getSize(), state == state2 ? "yes" : "NO", diffs);
            CHECK (state == state2, "restored state differs");
            CHECK (diffs == 0, "continuous parameter mismatch");
        }
    }

    // ------------------------------------------------------------------ editor
    {
        std::unique_ptr<AudioProcessorEditor> ed (inst->createEditorIfNeeded());
        CHECK (ed != nullptr, "no editor");
        if (ed != nullptr)
        {
            std::printf ("[editor] opened at %dx%d, resizable=%d\n", ed->getWidth(), ed->getHeight(), (int) ed->isResizable());
            ed->setSize (900, 900);
            MessageManager::getInstance()->runDispatchLoopUntil (300);
            std::printf ("  resized to %dx%d\n", ed->getWidth(), ed->getHeight());
            ed.reset();
            MessageManager::getInstance()->runDispatchLoopUntil (100);
            std::printf ("  closed cleanly\n");
        }
    }

    inst.reset();
    std::printf ("\n%s (%d failures)\n", failures == 0 ? "VST3 HOST CHECK PASSED" : "VST3 HOST CHECK FAILED", failures);
    return failures == 0 ? 0 : 1;
}
