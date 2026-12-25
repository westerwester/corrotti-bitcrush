// =============================================================================
//  CORROTTI BITCRUSH - Widgets.h
//  Parameter-bound controls. Every widget is attached to its APVTS parameter
//  (host automation, undo, double-click = default value, tooltips).
// =============================================================================
#pragma once

#include "Theme.h"
#include "../plugin/PluginProcessor.h"

namespace corrotti::ui
{

/** Tooltip text for a parameter: name + description (+ hint). */
juce::String tooltipFor (int pid);

// -----------------------------------------------------------------------------
class PixelKnob final : public juce::Component
{
public:
    PixelKnob (CorrottiBitcrushProcessor& p, int pid, const juce::String& label, bool bipolar = false);

    void paint (juce::Graphics&) override;
    void resized() override;

    juce::Slider slider;

private:
    juce::String label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// -----------------------------------------------------------------------------
class ParamChip final : public juce::TextButton
{
public:
    ParamChip (CorrottiBitcrushProcessor& p, int pid, const juce::String& text, const juce::String& style = "chip");

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

// -----------------------------------------------------------------------------
class ChoiceBox final : public juce::ComboBox
{
public:
    ChoiceBox (CorrottiBitcrushProcessor& p, int pid);

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

// -----------------------------------------------------------------------------
/** Segmented selector for short choice lists (with optional pixel icons). */
class SegmentSelector final : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class Icons { none, waves, filters };

    SegmentSelector (CorrottiBitcrushProcessor& p, int pid, juce::StringArray labels,
                     bool vertical = false, Icons icons = Icons::none);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    int indexAt (juce::Point<int>) const;
    juce::Rectangle<float> segment (int i) const;
    void drawIcon (juce::Graphics&, int index, juce::Rectangle<float>, juce::Colour) const;

    juce::StringArray labels;
    bool vertical;
    Icons icons;
    int selected = 0, hover = -1;
    juce::ParameterAttachment attachment;
};

// -----------------------------------------------------------------------------
/** Bipolar bar used by the modulation matrix. */
class MatrixSlider final : public juce::Component
{
public:
    MatrixSlider (CorrottiBitcrushProcessor& p, int pid);
    void resized() override { slider.setBounds (getLocalBounds()); }
    juce::Slider slider;

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

} // namespace corrotti::ui
