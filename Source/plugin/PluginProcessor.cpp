// =============================================================================
//  CORROTTI BITCRUSH - PluginProcessor.cpp
// =============================================================================
#include "PluginProcessor.h"
#include "PluginEditor.h"

#include "../core/ParamMapping.h"
#include "../core/Randomizer.h"

using namespace corrotti;

// =============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout CorrottiBitcrushProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& s = spec (i);
        const juce::ParameterID pid { s.id, 1 };

        switch (s.type)
        {
            case ParamType::Float:
            {
                juce::NormalisableRange<float> range (
                    s.minValue, s.maxValue,
                    [i] (float, float, float n) { return fromNormalised (i, n); },
                    [i] (float, float, float v) { return toNormalised (i, v); },
                    [i] (float, float, float v) { return snapToLegal (i, v); });

                auto attributes = juce::AudioParameterFloatAttributes()
                    .withStringFromValueFunction ([i] (float v, int) { return juce::String (formatValue (i, v)); })
                    .withValueFromStringFunction ([i] (const juce::String& t) { return parseValue (i, t.toStdString()); });

                layout.add (std::make_unique<juce::AudioParameterFloat> (pid, s.name, range, s.defaultValue, attributes));
                break;
            }
            case ParamType::Choice:
            {
                juce::StringArray choices;
                for (int k = 0; k < s.numChoices; ++k)
                    choices.add (s.choices[k]);
                layout.add (std::make_unique<juce::AudioParameterChoice> (pid, s.name, choices, (int) s.defaultValue));
                break;
            }
            case ParamType::Bool:
            default:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, s.name, s.defaultValue >= 0.5f));
                break;
        }
    }
    return layout;
}

// =============================================================================
CorrottiBitcrushProcessor::CorrottiBitcrushProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "CORROTTI_BITCRUSH", createParameterLayout()),
      presets (apvts, undoManager)
{
    for (int i = 0; i < kNumParams; ++i)
    {
        raw[(size_t) i]    = apvts.getRawParameterValue (spec (i).id);
        params[(size_t) i] = apvts.getParameter (spec (i).id);
        jassert (raw[(size_t) i] != nullptr && params[(size_t) i] != nullptr);
        values[i] = spec (i).defaultValue;
    }
    setLatencySamples (engine.getLatencySamples());
}

bool CorrottiBitcrushProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void CorrottiBitcrushProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentRate = sampleRate;
    engine.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (engine.getLatencySamples());
}

void CorrottiBitcrushProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int nIn  = getTotalNumInputChannels();
    const int nOut = getTotalNumOutputChannels();
    for (int c = nIn; c < nOut; ++c)
        buffer.clear (c, 0, numSamples);

    const int nch = std::min ({ 2, nIn, nOut, buffer.getNumChannels() });
    if (nch <= 0 || numSamples <= 0)
        return;

    for (int i = 0; i < kNumParams; ++i)
        values[i] = raw[(size_t) i]->load (std::memory_order_relaxed);
    engine.setParameters (makeEngineParams (values));

    dsp::Transport t;
    if (auto* ph = getPlayHead())
    {
        if (const auto pos = ph->getPosition())
        {
            if (const auto bpm = pos->getBpm())          t.bpm = *bpm;
            if (const auto ppq = pos->getPpqPosition())  { t.ppq = *ppq; t.hasPpq = true; }
            t.isPlaying = pos->getIsPlaying();
        }
    }
    hostBpm.store (t.bpm, std::memory_order_relaxed);
    hostPlaying.store (t.isPlaying, std::memory_order_relaxed);

    engine.process (buffer.getArrayOfWritePointers(), nch, numSamples, t);
}

void CorrottiBitcrushProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int nch = std::min ({ 2, getTotalNumInputChannels(), getTotalNumOutputChannels(), buffer.getNumChannels() });
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, numSamples);
    if (nch > 0 && numSamples > 0)
        engine.processBypassed (buffer.getArrayOfWritePointers(), nch, numSamples);   // keeps latency compensation
}

juce::AudioProcessorEditor* CorrottiBitcrushProcessor::createEditor()
{
    return new CorrottiBitcrushEditor (*this);
}

// =============================================================================
void CorrottiBitcrushProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", presets.getCurrentName(), nullptr);
    state.setProperty ("presetModified", presets.isModified(), nullptr);
    state.setProperty ("uiWidth", editorWidth.load(), nullptr);
    state.setProperty ("uiTab", editorTab.load(), nullptr);
    state.setProperty ("pluginVersion", JucePlugin_VersionString, nullptr);

    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void CorrottiBitcrushProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    const auto tree = juce::ValueTree::fromXml (*xml);
    apvts.replaceState (tree);

    editorWidth = juce::jlimit (512, 1536, (int) tree.getProperty ("uiWidth", 820));
    editorTab   = juce::jlimit (0, 2, (int) tree.getProperty ("uiTab", 0));

    // thread-safe: only stores the name; the browser index is resolved on the message thread
    presets.restoreFromState (tree.getProperty ("presetName", "").toString(),
                              (bool) tree.getProperty ("presetModified", false));
}

// =============================================================================
void CorrottiBitcrushProcessor::randomize()
{
    float v[kNumParams];
    for (int i = 0; i < kNumParams; ++i)
        v[i] = getParamValue (i);

    const float amount = v[pRandAmount] * 0.01f;
    randomizeValues (v, amount, (uint64_t) juce::Random::getSystemRandom().nextInt64());

    undoManager.beginNewTransaction ("Randomize");
    for (int i = 0; i < kNumParams; ++i)
    {
        if (! spec (i).randomizable)
            continue;
        auto& p = getParam (i);
        const float norm = p.convertTo0to1 (v[i]);
        if (std::abs (p.getValue() - norm) > 1.0e-7f)
            p.setValueNotifyingHost (norm);
    }
}

// =============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CorrottiBitcrushProcessor();
}
