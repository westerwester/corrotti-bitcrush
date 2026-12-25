// =============================================================================
//  CORROTTI BITCRUSH - Theme.h
//  Palette sampled from the cover artwork (ghost-violet fog, acid pixel green,
//  corrupted magenta), embedded fonts and the custom LookAndFeel.
// =============================================================================
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace corrotti::ui
{

namespace col
{
    const juce::Colour ink       { 0xff07051a };
    const juce::Colour glass     { 0xb8110a2e };
    const juce::Colour glassTop  { 0xc81a1146 };
    const juce::Colour edge      { 0xff7d5cff };
    const juce::Colour edgeDim   { 0x8a6a4cd6 };
    const juce::Colour acid      { 0xff62ff8e };
    const juce::Colour acidDim   { 0xff2c7d48 };
    const juce::Colour violet    { 0xff9d70ff };
    const juce::Colour magenta   { 0xffff4fb0 };
    const juce::Colour cyan      { 0xff59e6ff };
    const juce::Colour ice       { 0xffdbe7ff };
    const juce::Colour text      { 0xffe8edff };
    const juce::Colour textDim   { 0xff9095c8 };
    const juce::Colour off       { 0xff2a2352 };
    const juce::Colour hot       { 0xffff5470 };
    const juce::Colour amber     { 0xffffb347 };
}

/** Embedded DejaVu Sans Mono (Bitstream Vera licence). Shared by all editors. */
struct Fonts
{
    Fonts();
    juce::Typeface::Ptr bold, regular;
};

juce::Font mono (float height, bool bold = true);

/** Glass panel with pixel corner marks and a title. */
void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, bool hasTitle = true);

/** Text with a chromatic-aberration split (cyan / magenta ghosts). */
void drawGlitchText (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Font f,
                     juce::Justification j, float split, juce::Colour main);

class CorrottiLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    CorrottiLookAndFeel();

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcutKeyText, const juce::Drawable* icon,
                            const juce::Colour* textColour) override;
    void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>&, const juce::String&) override;
    juce::Font getPopupMenuFont() override;

    void drawTooltip (juce::Graphics&, const juce::String& text, int w, int h) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                           juce::Rectangle<int> parentArea) override;

    void drawCornerResizer (juce::Graphics&, int w, int h, bool over, bool dragging) override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowTitleFont() override;

private:
    juce::SharedResourcePointer<Fonts> fonts;
};

} // namespace corrotti::ui
