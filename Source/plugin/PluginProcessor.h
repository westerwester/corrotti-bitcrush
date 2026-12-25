// =============================================================================
//  CORROTTI BITCRUSH - PluginProcessor.h
// =============================================================================
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "../core/ParamSpecs.h"
#include "../dsp/Engine.h"
#include "PresetManager.h"

#include <array>
#include <atomic>

class CorrottiBitcrushProcessor final : public juce::AudioProcessor
{
public:
    CorrottiBitcrushProcessor();
    ~CorrottiBitcrushProcessor() override = default;

    // ------------------------------------------------------------------ audio
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    // ------------------------------------------------------------------ editor
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    // ------------------------------------------------------------------ info
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    // Presets live in the plugin's own browser: a single host program avoids
    // hosts calling setCurrentProgram() from the audio thread.
    int getNumPrograms() override                             { return 1; }
    int getCurrentProgram() override                          { return 0; }
    void setCurrentProgram (int) override                     {}
    const juce::String getProgramName (int) override          { return presets.getCurrentName(); }
    void changeProgramName (int, const juce::String&) override {}

    // ------------------------------------------------------------------ state
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ------------------------------------------------------------------ GUI helpers (message thread)
    void randomize();
    float getParamValue (int pid) const noexcept   { return raw[(size_t) pid]->load (std::memory_order_relaxed); }
    juce::RangedAudioParameter& getParam (int pid) const noexcept { return *params[(size_t) pid]; }
    corrotti::dsp::MeterData& getMeters() noexcept { return engine.getMeters(); }
    int getLatency() const noexcept                 { return engine.getLatencySamples(); }
    double getCurrentSampleRate() const noexcept    { return currentRate.load(); }
    double getHostBpm() const noexcept              { return hostBpm.load(); }
    bool isHostPlaying() const noexcept             { return hostPlaying.load(); }

    juce::UndoManager undoManager { 30000, 30 };
    juce::AudioProcessorValueTreeState apvts;
    corrotti::PresetManager presets;

    std::atomic<int> editorWidth { 820 };
    std::atomic<int> editorTab { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    std::array<std::atomic<float>*, corrotti::kNumParams> raw {};
    std::array<juce::RangedAudioParameter*, corrotti::kNumParams> params {};
    float values[corrotti::kNumParams] {};

    corrotti::dsp::Engine engine;

    std::atomic<double> currentRate { 44100.0 }, hostBpm { 120.0 };
    std::atomic<bool>   hostPlaying { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CorrottiBitcrushProcessor)
};
