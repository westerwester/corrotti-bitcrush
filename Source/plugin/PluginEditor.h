// =============================================================================
//  CORROTTI BITCRUSH - PluginEditor.h
//  The whole interface is laid out on a fixed 1024 x 1024 design canvas (the
//  size of the artwork) and scaled with an AffineTransform, so the GUI keeps
//  its proportions at every size (aspect-locked resizing 512 .. 1536 px).
// =============================================================================
#pragma once

#include "PluginProcessor.h"
#include "../gui/Theme.h"

class CorrottiBitcrushEditor final : public juce::AudioProcessorEditor
{
public:
    static constexpr int kDesignSize = 1024;

    explicit CorrottiBitcrushEditor (CorrottiBitcrushProcessor&);
    ~CorrottiBitcrushEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    class MainView;

private:
    CorrottiBitcrushProcessor& proc;
    corrotti::ui::CorrottiLookAndFeel lnf;      // declared first: destroyed last
    std::unique_ptr<MainView> view;
    juce::TooltipWindow tooltips { this, 650 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CorrottiBitcrushEditor)
};
