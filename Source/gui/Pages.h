// =============================================================================
//  CORROTTI BITCRUSH - Pages.h
//  The three pages of the bottom tab section (GLITCH / MODULATION / STEREO+ENGINE)
//  plus a tiny helper that owns and places child components.
// =============================================================================
#pragma once

#include "Displays.h"
#include "Widgets.h"

#include <memory>
#include <vector>

namespace corrotti::ui
{

/** Owns child components and places them at fixed design coordinates. */
struct ComponentOwner
{
    template <typename T, typename... Args>
    T& place (juce::Component& parent, juce::Rectangle<int> bounds, Args&&... args)
    {
        auto c = std::make_unique<T> (std::forward<Args> (args)...);
        auto& ref = *c;
        parent.addAndMakeVisible (ref);
        ref.setBounds (bounds);
        owned.push_back (std::move (c));
        return ref;
    }

    std::vector<std::unique_ptr<juce::Component>> owned;
};

// -----------------------------------------------------------------------------
class GlitchPage final : public juce::Component
{
public:
    explicit GlitchPage (CorrottiBitcrushProcessor&);
    void paint (juce::Graphics&) override;

private:
    ComponentOwner items;
};

// -----------------------------------------------------------------------------
class LfoBlock final : public juce::Component, private juce::Timer
{
public:
    LfoBlock (CorrottiBitcrushProcessor&, int lfoIndex);
    ~LfoBlock() override { stopTimer(); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    CorrottiBitcrushProcessor& proc;
    int index;
    ComponentOwner items;
    PixelKnob* rate = nullptr;
    ChoiceBox* division = nullptr;
};

class ModMatrix final : public juce::Component
{
public:
    explicit ModMatrix (CorrottiBitcrushProcessor&);
    void paint (juce::Graphics&) override;

private:
    ComponentOwner items;
};

class ModPage final : public juce::Component
{
public:
    explicit ModPage (CorrottiBitcrushProcessor&);

private:
    ComponentOwner items;
};

// -----------------------------------------------------------------------------
class StereoEnginePage final : public juce::Component, private juce::Timer
{
public:
    explicit StereoEnginePage (CorrottiBitcrushProcessor&);
    ~StereoEnginePage() override { stopTimer(); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override { repaint (infoArea); }
    CorrottiBitcrushProcessor& proc;
    ComponentOwner items;
    juce::Rectangle<int> infoArea { 780, 24, 206, 178 };
};

} // namespace corrotti::ui
