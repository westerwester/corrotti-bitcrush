// =============================================================================
//  CORROTTI BITCRUSH - Theme.cpp
// =============================================================================
#include "Theme.h"

#include <CorrottiAssets.h>

namespace corrotti::ui
{
using namespace juce;

// =============================================================================
Fonts::Fonts()
{
    bold    = Typeface::createSystemTypefaceFor (CorrottiAssets::mono_bold_ttf,    (size_t) CorrottiAssets::mono_bold_ttfSize);
    regular = Typeface::createSystemTypefaceFor (CorrottiAssets::mono_regular_ttf, (size_t) CorrottiAssets::mono_regular_ttfSize);
}

Font mono (float height, bool bold)
{
    SharedResourcePointer<Fonts> f;   // cheap: the LookAndFeel keeps the shared instance alive
    const auto& tf = bold ? f->bold : f->regular;
    if (tf == nullptr)
        return Font (FontOptions (Font::getDefaultMonospacedFontName(), height, bold ? Font::bold : Font::plain));
    return Font (FontOptions (tf).withHeight (height));
}

void drawGlitchText (Graphics& g, const String& t, Rectangle<float> r, Font f, Justification j, float split, Colour main)
{
    g.setFont (f);
    g.setColour (col::magenta.withAlpha (0.75f));
    g.drawText (t, r.translated (-split, 0.0f), j, false);
    g.setColour (col::cyan.withAlpha (0.75f));
    g.drawText (t, r.translated (split, 0.0f), j, false);
    g.setColour (main);
    g.drawText (t, r, j, false);
}

void drawPanel (Graphics& g, Rectangle<float> r, const String& title, bool hasTitle)
{
    // drop shadow
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r.translated (0.0f, 3.0f).expanded (1.0f), 7.0f);

    // glass body
    ColourGradient body (col::glassTop, r.getX(), r.getY(), col::glass, r.getX(), r.getBottom(), false);
    g.setGradientFill (body);
    g.fillRoundedRectangle (r, 6.0f);

    g.setColour (Colours::white.withAlpha (0.07f));
    g.fillRect (r.getX() + 6.0f, r.getY() + 1.0f, r.getWidth() - 12.0f, 1.0f);
    g.setColour (col::edgeDim);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);

    // pixel corner marks
    const float p = 3.0f;
    g.setColour (col::acid.withAlpha (0.9f));
    for (auto c : { r.getTopLeft(), r.getTopRight(), r.getBottomLeft(), r.getBottomRight() })
    {
        const float sx = c.x < r.getCentreX() ? 1.0f : -1.0f;
        const float sy = c.y < r.getCentreY() ? 1.0f : -1.0f;
        const float x0 = c.x + sx * 4.0f - (sx < 0 ? p : 0.0f);
        const float y0 = c.y + sy * 4.0f - (sy < 0 ? p : 0.0f);
        g.fillRect (x0, y0, p, p);
        g.fillRect (x0 + sx * (p + 1.0f), y0, p, p);
        g.fillRect (x0, y0 + sy * (p + 1.0f), p, p);
    }

    if (hasTitle)
    {
        auto tr = r.withHeight (24.0f).reduced (14.0f, 0.0f);
        g.setColour (col::acid);
        g.fillRect (tr.getX(), tr.getCentreY() - 3.0f, 6.0f, 6.0f);
        g.setColour (col::magenta.withAlpha (0.8f));
        g.fillRect (tr.getX() + 7.0f, tr.getCentreY() - 3.0f, 2.0f, 6.0f);
        g.setFont (mono (12.5f).withExtraKerningFactor (0.14f));
        g.setColour (col::text);
        g.drawText (title, tr.withTrimmedLeft (14.0f), Justification::centredLeft, false);
        g.setColour (col::edgeDim.withAlpha (0.45f));
        g.fillRect (r.getX() + 10.0f, r.getY() + 24.0f, r.getWidth() - 20.0f, 1.0f);
    }
}

// =============================================================================
CorrottiLookAndFeel::CorrottiLookAndFeel()
{
    setColour (ResizableWindow::backgroundColourId, col::ink);

    setColour (PopupMenu::backgroundColourId, Colour (0xf20b0824));
    setColour (PopupMenu::textColourId, col::ice);
    setColour (PopupMenu::headerTextColourId, col::acid);
    setColour (PopupMenu::highlightedBackgroundColourId, col::violet.withAlpha (0.35f));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);

    setColour (ComboBox::backgroundColourId, Colour (0xff0d0a26));
    setColour (ComboBox::textColourId, col::ice);
    setColour (ComboBox::outlineColourId, col::edgeDim);
    setColour (ComboBox::arrowColourId, col::acid);
    setColour (ComboBox::focusedOutlineColourId, col::violet);

    setColour (TooltipWindow::backgroundColourId, Colour (0xf00b0824));
    setColour (TooltipWindow::textColourId, col::ice);
    setColour (TooltipWindow::outlineColourId, col::acid);

    setColour (AlertWindow::backgroundColourId, Colour (0xff120c30));
    setColour (AlertWindow::textColourId, col::ice);
    setColour (AlertWindow::outlineColourId, col::edge);

    setColour (TextEditor::backgroundColourId, Colour (0xff0b0820));
    setColour (TextEditor::textColourId, col::ice);
    setColour (TextEditor::outlineColourId, col::edgeDim);
    setColour (TextEditor::focusedOutlineColourId, col::acid);
    setColour (TextEditor::highlightColourId, col::violet.withAlpha (0.4f));
    setColour (CaretComponent::caretColourId, col::acid);

    setColour (TextButton::buttonColourId, Colour (0xff15103a));
    setColour (TextButton::buttonOnColourId, col::acid.withAlpha (0.2f));
    setColour (TextButton::textColourOffId, col::text);
    setColour (TextButton::textColourOnId, col::acid);
    setColour (Label::textColourId, col::ice);
}

Typeface::Ptr CorrottiLookAndFeel::getTypefaceForFont (const Font& f)
{
    const auto name = f.getTypefaceName();
    if (fonts->regular != nullptr
        && (name == Font::getDefaultSansSerifFontName() || name == Font::getDefaultMonospacedFontName()
            || name == Font::getDefaultSerifFontName()))
        return f.isBold() ? fonts->bold : fonts->regular;

    return LookAndFeel_V4::getTypefaceForFont (f);
}

// =============================================================================
void CorrottiLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                            float a0, float a1, Slider& s)
{
    const auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float size  = jmin (bounds.getWidth(), bounds.getHeight());
    const auto  c     = bounds.getCentre();
    const float R     = size * 0.5f;
    const bool  bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const bool  hot     = s.isMouseOverOrDragging() && s.isEnabled();

    const float va   = a0 + pos * (a1 - a0);
    const float midA = 0.5f * (a0 + a1);

    // ---------------------------------------------------------------- pixel ring
    const int   N     = jlimit (18, 40, roundToInt (R * 0.62f));
    const float ringR = R * 0.86f;
    const float px    = jmax (2.0f, R * 0.12f);
    for (int i = 0; i < N; ++i)
    {
        const float t = ((float) i + 0.5f) / (float) N;
        const float a = a0 + t * (a1 - a0);
        const bool lit = bipolar ? (a >= jmin (midA, va) && a <= jmax (midA, va)) : (a <= va);
        const auto p = c.getPointOnCircumference (ringR, a);

        if (lit)
        {
            const auto cc = col::acid.interpolatedWith (col::magenta, bipolar ? std::abs (t - 0.5f) * 1.6f : t * 0.9f);
            g.setColour (cc.withAlpha (hot ? 0.35f : 0.22f));
            g.fillRect (Rectangle<float> (px * 2.0f, px * 2.0f).withCentre (p));
            g.setColour (cc);
        }
        else
        {
            g.setColour (col::off);
        }
        g.fillRect (Rectangle<float> (px, px).withCentre (p));
    }

    // ---------------------------------------------------------------- body
    const float br   = R * 0.62f;
    const auto  body = Rectangle<float> (br * 2.0f, br * 2.0f).withCentre (c);
    ColourGradient grad (Colour (0xff2c2163), c.x - br * 0.4f, c.y - br * 0.7f,
                         Colour (0xff0a0720), c.x + br * 0.5f, c.y + br * 0.9f, false);
    g.setGradientFill (grad);
    g.fillEllipse (body);
    {
        Graphics::ScopedSaveState ss (g);
        Path clip;
        clip.addEllipse (body);
        g.reduceClipRegion (clip);
        g.setColour (Colours::white.withAlpha (0.04f));
        for (float yy = body.getY(); yy < body.getBottom(); yy += 3.0f)
            g.fillRect (body.getX(), yy, body.getWidth(), 1.0f);
    }
    g.setColour (hot ? col::violet : col::edgeDim);
    g.drawEllipse (body, 1.4f);

    // ---------------------------------------------------------------- pointer (chromatic split)
    const auto  p0 = c.getPointOnCircumference (br * 0.22f, va);
    const auto  p1 = c.getPointOnCircumference (br * 0.92f, va);
    const float lw = jmax (1.6f, R * 0.06f);
    g.setColour (col::magenta.withAlpha (0.75f));
    g.drawLine (Line<float> (p0.translated (-1.3f, 0.0f), p1.translated (-1.3f, 0.0f)), lw);
    g.setColour (col::cyan.withAlpha (0.75f));
    g.drawLine (Line<float> (p0.translated (1.3f, 0.0f), p1.translated (1.3f, 0.0f)), lw);
    g.setColour (col::ice);
    g.drawLine (Line<float> (p0, p1), lw);

    g.setColour (hot ? col::acid : col::violet);
    g.fillRect (Rectangle<float> (R * 0.1f, R * 0.1f).withCentre (c));
}

void CorrottiLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                            Slider::SliderStyle, Slider& s)
{
    const auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (0.5f);
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const bool hot = s.isMouseOverOrDragging();

    g.setColour (Colour (0xe00b0822));
    g.fillRect (r);

    const float zero = bipolar ? r.getCentreX() : r.getX();
    const float lo = jmin (zero, pos), hi = jmax (zero, pos);
    const bool positive = pos >= zero;
    for (float cx = r.getX() + 2.0f; cx + 3.0f <= r.getRight() - 1.0f; cx += 5.0f)
    {
        const float mid = cx + 1.5f;
        const bool lit = mid >= lo && mid <= hi && std::abs (pos - zero) > 0.5f;
        g.setColour (lit ? (positive ? col::acid : col::magenta) : col::off.withAlpha (0.7f));
        g.fillRect (cx, r.getY() + 3.0f, 3.0f, r.getHeight() - 6.0f);
    }
    if (bipolar)
    {
        g.setColour (col::ice.withAlpha (0.6f));
        g.fillRect (zero - 0.5f, r.getY() + 1.0f, 1.0f, r.getHeight() - 2.0f);
    }
    g.setColour (hot ? col::violet : col::edgeDim);
    g.drawRect (r, 1.0f);

    const auto txt = s.getTextFromValue (s.getValue());
    g.setFont (mono (10.5f));
    g.setColour (Colours::black.withAlpha (0.7f));
    g.drawText (txt, r.reduced (5.0f, 0.0f).translated (1.0f, 1.0f), Justification::centredRight, false);
    g.setColour (col::ice);
    g.drawText (txt, r.reduced (5.0f, 0.0f), Justification::centredRight, false);
}

// =============================================================================
void CorrottiLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const auto style = b.getProperties().getWithDefault ("style", "action").toString();
    const bool on = b.getToggleState();
    const float alpha = b.isEnabled() ? 1.0f : 0.35f;

    if (style == "tab")
    {
        g.setColour ((on ? col::glassTop : Colour (0x600b0822)).withMultipliedAlpha (alpha));
        g.fillRect (r);
        g.setColour ((on ? col::acid : (over ? col::violet : col::edgeDim)).withMultipliedAlpha (alpha));
        g.fillRect (r.getX(), r.getBottom() - 2.0f, r.getWidth(), 2.0f);
        return;
    }

    if (style == "chip" || style == "freeze")
    {
        const bool big = style == "freeze";
        const auto accent = big ? col::cyan : col::acid;
        g.setColour ((on ? accent.withAlpha (big ? 0.28f : 0.16f) : Colour (0xe00d0a26)).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (r, 3.0f);
        if (on && big)
        {
            g.setColour (accent.withAlpha (0.25f));
            g.drawRoundedRectangle (r.expanded (1.5f), 4.0f, 2.0f);
        }
        g.setColour ((on ? accent : (over ? col::violet : col::edgeDim)).withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (r, 3.0f, 1.0f);

        // LED pixel
        const float led = jmin (8.0f, r.getHeight() * 0.36f);
        const auto ledR = Rectangle<float> (led, led).withCentre ({ r.getX() + 6.0f + led * 0.5f, r.getCentreY() });
        if (on)
        {
            g.setColour (accent.withAlpha (0.35f));
            g.fillRect (ledR.expanded (2.0f));
        }
        g.setColour ((on ? accent : col::off).withMultipliedAlpha (alpha));
        g.fillRect (ledR);
        return;
    }

    // default action buttons
    auto fill = Colour (0xe015103a);
    if (down)      fill = col::violet.withAlpha (0.45f);
    else if (over) fill = Colour (0xf0221a52);
    if (on)        fill = col::acid.withAlpha (0.18f);
    g.setColour (fill.withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour ((over || on ? col::violet : col::edgeDim).withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
}

Font CorrottiLookAndFeel::getTextButtonFont (TextButton& b, int h)
{
    const auto style = b.getProperties().getWithDefault ("style", "action").toString();
    if (style == "freeze") return mono (jmin (13.5f, (float) h * 0.45f)).withExtraKerningFactor (0.06f);
    return mono (jmin (12.0f, (float) h * 0.55f)).withExtraKerningFactor (0.06f);
}

void CorrottiLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool over, bool)
{
    const auto style = b.getProperties().getWithDefault ("style", "action").toString();
    const bool on = b.getToggleState();
    auto r = b.getLocalBounds().toFloat();

    Colour c = col::text;
    if (style == "chip")        { c = on ? col::acid : (over ? col::text : col::textDim); r.removeFromLeft (jmin (8.0f, r.getHeight() * 0.36f) + 8.0f); }
    else if (style == "freeze") { c = on ? col::cyan : (over ? col::text : col::ice); r.removeFromLeft (12.0f); }
    else if (style == "tab")    { c = on ? col::text : (over ? col::ice : col::textDim); }
    if (! b.isEnabled()) c = c.withMultipliedAlpha (0.35f);

    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (c);
    g.drawText (b.getButtonText(), r.reduced (2.0f, 0.0f), Justification::centred, false);
}

// =============================================================================
void CorrottiLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    const auto r = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    const bool hot = box.isMouseOver (true) || box.isPopupActive();
    g.setColour (Colour (0xe00d0a26));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (hot ? col::violet : col::edgeDim);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);

    // pixel arrow
    const float s = 2.0f;
    const float ax = r.getRight() - 14.0f, ay = r.getCentreY() - 2.0f;
    g.setColour (box.isEnabled() ? col::acid : col::off);
    g.fillRect (ax,         ay,     s * 3.0f + 1.0f, s);
    g.fillRect (ax + s,     ay + s, s + 1.0f,        s);
}

Font CorrottiLookAndFeel::getComboBoxFont (ComboBox& box)
{
    return mono (jmin (12.5f, (float) box.getHeight() * 0.55f));
}

void CorrottiLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (5, 1, box.getWidth() - 22, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (Justification::centredLeft);
}

// =============================================================================
void CorrottiLookAndFeel::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (findColour (PopupMenu::backgroundColourId));
    g.setColour (Colours::white.withAlpha (0.025f));
    for (int yy = 0; yy < h; yy += 3)
        g.fillRect (0, yy, w, 1);
    g.setColour (col::edge);
    g.drawRect (0, 0, w, h, 1);
}

void CorrottiLookAndFeel::drawPopupMenuItem (Graphics& g, const Rectangle<int>& area, bool isSeparator, bool isActive,
                                             bool isHighlighted, bool isTicked, bool hasSubMenu, const String& text,
                                             const String& shortcutKeyText, const Drawable*, const Colour* textColour)
{
    if (isSeparator)
    {
        g.setColour (col::edgeDim);
        g.fillRect (area.reduced (8, 0).withHeight (1).withY (area.getCentreY()));
        return;
    }

    auto r = area.reduced (2, 0);
    if (isHighlighted && isActive)
    {
        g.setColour (findColour (PopupMenu::highlightedBackgroundColourId));
        g.fillRect (r);
        g.setColour (col::acid);
        g.fillRect (r.getX(), r.getY(), 2, r.getHeight());
    }

    const auto tickArea = r.removeFromLeft (r.getHeight());
    if (isTicked)
    {
        g.setColour (col::acid);
        g.fillRect (tickArea.toFloat().withSizeKeepingCentre (7.0f, 7.0f));
    }

    Colour c = textColour != nullptr ? *textColour : findColour (PopupMenu::textColourId);
    if (isHighlighted && isActive) c = findColour (PopupMenu::highlightedTextColourId);
    if (! isActive) c = c.withAlpha (0.4f);
    g.setColour (c);
    g.setFont (getPopupMenuFont());

    if (hasSubMenu)
    {
        const auto ar = r.removeFromRight (r.getHeight()).toFloat();
        g.setColour (col::acid);
        g.fillRect (ar.getCentreX() - 1.0f, ar.getCentreY() - 4.0f, 2.0f, 8.0f);
        g.fillRect (ar.getCentreX() + 1.0f, ar.getCentreY() - 2.0f, 2.0f, 4.0f);
        g.setColour (c);
    }

    if (shortcutKeyText.isNotEmpty())
        g.drawText (shortcutKeyText, r.removeFromRight (90), Justification::centredRight, true);

    g.drawText (text, r, Justification::centredLeft, true);
}

void CorrottiLookAndFeel::drawPopupMenuSectionHeader (Graphics& g, const Rectangle<int>& area, const String& name)
{
    g.setFont (mono (11.5f).withExtraKerningFactor (0.12f));
    g.setColour (col::acid);
    g.drawText (name.toUpperCase(), area.reduced (12, 0), Justification::bottomLeft, true);
}

Font CorrottiLookAndFeel::getPopupMenuFont()  { return mono (14.0f, false); }

// =============================================================================
static TextLayout layoutTooltip (const String& text)
{
    AttributedString s;
    s.setJustification (Justification::centredLeft);
    s.append (text, mono (12.5f, false), col::ice);
    TextLayout tl;
    tl.createLayoutWithBalancedLineLengths (s, 340.0f);
    return tl;
}

Rectangle<int> CorrottiLookAndFeel::getTooltipBounds (const String& tipText, Point<int> screenPos, Rectangle<int> parentArea)
{
    const auto tl = layoutTooltip (tipText);
    const int w = (int) (tl.getWidth() + 20.0f), h = (int) (tl.getHeight() + 14.0f);
    return Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 22,
                           screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6)  : screenPos.y + 8,
                           w, h).constrainedWithin (parentArea);
}

void CorrottiLookAndFeel::drawTooltip (Graphics& g, const String& text, int w, int h)
{
    const auto r = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h);
    g.setColour (findColour (TooltipWindow::backgroundColourId));
    g.fillRect (r);
    g.setColour (col::acid);
    g.drawRect (r, 1.0f);
    g.fillRect (0.0f, 0.0f, 3.0f, (float) h);
    layoutTooltip (text).draw (g, r.reduced (10.0f, 7.0f));
}

void CorrottiLookAndFeel::drawCornerResizer (Graphics& g, int w, int h, bool over, bool dragging)
{
    g.setColour ((over || dragging) ? col::acid : col::edgeDim);
    const float s = 3.0f;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j <= i; ++j)
            g.fillRect ((float) w - (float) (j + 1) * (s + 2.0f), (float) h - (float) (i - j + 1) * (s + 2.0f), s, s);
}

Font CorrottiLookAndFeel::getAlertWindowMessageFont() { return mono (14.0f, false); }
Font CorrottiLookAndFeel::getAlertWindowTitleFont()   { return mono (17.0f); }

} // namespace corrotti::ui
