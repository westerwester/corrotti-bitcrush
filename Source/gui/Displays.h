// =============================================================================
//  CORROTTI BITCRUSH - Displays.h
//  Real-time visualisation. All data comes from the engine's lock-free
//  MeterData (atomics written by the audio thread, read here at 20-30 Hz).
// =============================================================================
#pragma once

#include "Theme.h"
#include "../plugin/PluginProcessor.h"

#include <array>

namespace corrotti::ui
{

/** Triggered oscilloscope: input ghost + crushed output staircase, quantisation
    grid, effective SR / bits readout and a live transfer-curve inset. */
class ScopeDisplay final : public juce::Component, private juce::Timer
{
public:
    explicit ScopeDisplay (CorrottiBitcrushProcessor&);
    ~ScopeDisplay() override { stopTimer(); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    static constexpr int kHist = 2048, kWin = 560;
    CorrottiBitcrushProcessor& proc;
    std::array<float, kHist> in {}, out {};
    int start = kHist - kWin;
    float zoom = 1.0f, effBits = 32.0f, effRate = 44100.0f;
};

/** LED-segment meters: IN L/R, OUT L/R and DMG (amount of processing). */
class LevelMeters final : public juce::Component, private juce::Timer
{
public:
    explicit LevelMeters (CorrottiBitcrushProcessor&);
    ~LevelMeters() override { stopTimer(); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    void drawBar (juce::Graphics&, juce::Rectangle<float>, float norm, float holdNorm, bool damage) const;

    CorrottiBitcrushProcessor& proc;
    float levelDb[4] { -90, -90, -90, -90 }, holdDb[4] { -90, -90, -90, -90 };
    int   holdFrames[4] {};
    float damage = 0.0f;
};

/** 32 LED cells lit up to the effective bit depth + effective sample rate bar. */
class BitLadder final : public juce::Component, private juce::Timer
{
public:
    explicit BitLadder (CorrottiBitcrushProcessor&);
    ~BitLadder() override { stopTimer(); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    CorrottiBitcrushProcessor& proc;
    float bits = 32.0f, rate = 44100.0f;
};

/** Transfer curve of the drive stage. */
class DriveCurveView final : public juce::Component, private juce::Timer
{
public:
    explicit DriveCurveView (CorrottiBitcrushProcessor&);
    ~DriveCurveView() override { stopTimer(); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    CorrottiBitcrushProcessor& proc;
    float lastDrive = -1.0f;
    int   lastMode = -1;
};

/** Shows the glitch event currently playing and the freeze state. */
class GlitchActivity final : public juce::Component, private juce::Timer
{
public:
    explicit GlitchActivity (CorrottiBitcrushProcessor&);
    ~GlitchActivity() override { stopTimer(); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    CorrottiBitcrushProcessor& proc;
    int type = 0, lastType = 0, flash = 0;
    bool frozen = false;
    std::array<int, 48> history {};
    int histPos = 0;
};

/** Scrolling trace of an LFO output (after depth). */
class LfoTrace final : public juce::Component, private juce::Timer
{
public:
    LfoTrace (CorrottiBitcrushProcessor&, int lfoIndex);
    ~LfoTrace() override { stopTimer(); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    CorrottiBitcrushProcessor& proc;
    int index;
    std::array<float, 96> trace {};
    int pos = 0;
};

} // namespace corrotti::ui
