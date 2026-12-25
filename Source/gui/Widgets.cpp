// =============================================================================
//  CORROTTI BITCRUSH - Widgets.cpp
// =============================================================================
#include "Widgets.h"

namespace corrotti::ui
{
using namespace juce;

String tooltipFor (int pid)
{
    const auto& s = spec (pid);
    String t;
    t << String (s.name).toUpperCase() << "\n" << String (CharPointer_UTF8 (s.tooltip));
    if (s.type == ParamType::Float)
        t << "\n[doppio click = default  |  Ctrl + trascina = regolazione fine]";
    return t;
}

static void setDefaultOnDoubleClick (Slider& s, CorrottiBitcrushProcessor& p, int pid)
{
    auto& param = p.getParam (pid);
    s.setDoubleClickReturnValue (true, (double) param.convertFrom0to1 (param.getDefaultValue()));
}

// =============================================================================
PixelKnob::PixelKnob (CorrottiBitcrushProcessor& p, int pid, const String& l, bool bipolar)
    : label (l)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.22f, MathConstants<float>::pi * 2.78f, true);
    slider.setMouseDragSensitivity (240);
    slider.setScrollWheelEnabled (true);
    slider.getProperties().set ("bipolar", bipolar);
    slider.setTooltip (tooltipFor (pid));
    slider.onValueChange = [this] { repaint(); };
    slider.onDragStart   = [this] { repaint(); };
    slider.onDragEnd     = [this] { repaint(); };
    addAndMakeVisible (slider);

    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, spec (pid).id, slider);
    setDefaultOnDoubleClick (slider, p, pid);
}

void PixelKnob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (15);
    r.removeFromBottom (16);
    const int s = jmin (r.getWidth(), r.getHeight());
    slider.setBounds (r.withSizeKeepingCentre (s, s));
}

void PixelKnob::paint (Graphics& g)
{
    const bool hot = slider.isMouseOverOrDragging();
    const float a = isEnabled() ? 1.0f : 0.4f;
    auto r = getLocalBounds().toFloat();

    g.setFont (mono (10.5f).withExtraKerningFactor (0.1f));
    g.setColour ((hot ? col::acid : col::textDim).withMultipliedAlpha (a));
    g.drawText (label, r.removeFromTop (14.0f), Justification::centred, false);

    const auto v = slider.getTextFromValue (slider.getValue());
    auto vr = r.removeFromBottom (15.0f);
    g.setFont (mono (11.5f, ! hot));
    g.setColour ((hot ? Colours::white : col::ice).withMultipliedAlpha (a));
    g.drawText (v, vr, Justification::centred, false);
}

// =============================================================================
ParamChip::ParamChip (CorrottiBitcrushProcessor& p, int pid, const String& buttonText, const String& style)
    : TextButton (buttonText)
{
    getProperties().set ("style", style);
    setClickingTogglesState (true);
    setTooltip (tooltipFor (pid));
    attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, spec (pid).id, *this);
}

// =============================================================================
ChoiceBox::ChoiceBox (CorrottiBitcrushProcessor& p, int pid)
{
    const auto& s = spec (pid);
    for (int i = 0; i < s.numChoices; ++i)
        addItem (s.choices[i], i + 1);
    setTooltip (tooltipFor (pid));
    setJustificationType (Justification::centredLeft);
    attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, s.id, *this);
}

// =============================================================================
SegmentSelector::SegmentSelector (CorrottiBitcrushProcessor& p, int pid, StringArray l, bool vert, Icons ic)
    : labels (std::move (l)), vertical (vert), icons (ic),
      attachment (p.getParam (pid),
                  [this] (float v) { selected = roundToInt (v); repaint(); },
                  &p.undoManager)
{
    setTooltip (tooltipFor (pid));
    setRepaintsOnMouseActivity (false);
    attachment.sendInitialUpdate();
}

Rectangle<float> SegmentSelector::segment (int i) const
{
    const auto r = getLocalBounds().toFloat();
    const int n = jmax (1, labels.size());
    if (vertical)
    {
        const float h = r.getHeight() / (float) n;
        return { r.getX(), r.getY() + h * (float) i, r.getWidth(), h };
    }
    const float w = r.getWidth() / (float) n;
    return { r.getX() + w * (float) i, r.getY(), w, r.getHeight() };
}

int SegmentSelector::indexAt (Point<int> pt) const
{
    for (int i = 0; i < labels.size(); ++i)
        if (segment (i).contains (pt.toFloat()))
            return i;
    return -1;
}

void SegmentSelector::mouseDown (const MouseEvent& e)
{
    const int i = indexAt (e.getPosition());
    if (i >= 0 && i != selected)
        attachment.setValueAsCompleteGesture ((float) i);
}

void SegmentSelector::mouseMove (const MouseEvent& e)
{
    const int i = indexAt (e.getPosition());
    if (i != hover) { hover = i; repaint(); }
}

void SegmentSelector::mouseExit (const MouseEvent&)
{
    hover = -1;
    repaint();
}

void SegmentSelector::drawIcon (Graphics& g, int index, Rectangle<float> r, Colour c) const
{
    Path p;
    const float x0 = r.getX(), x1 = r.getRight(), y0 = r.getY(), y1 = r.getBottom(), ym = r.getCentreY();
    const float w = r.getWidth();

    if (icons == Icons::waves)
    {
        switch (index)
        {
            case 0: // sine
                p.startNewSubPath (x0, ym);
                for (int i = 1; i <= 24; ++i)
                {
                    const float t = (float) i / 24.0f;
                    p.lineTo (x0 + t * w, ym - std::sin (t * MathConstants<float>::twoPi) * (ym - y0));
                }
                break;
            case 1: p.startNewSubPath (x0, ym); p.lineTo (x0 + w * 0.25f, y0); p.lineTo (x0 + w * 0.75f, y1); p.lineTo (x1, ym); break;
            case 2: p.startNewSubPath (x0, y1); p.lineTo (x0, y0); p.lineTo (x0 + w * 0.5f, y0); p.lineTo (x0 + w * 0.5f, y1); p.lineTo (x1, y1); p.lineTo (x1, y0); break;
            case 3: p.startNewSubPath (x0, y1); p.lineTo (x0 + w * 0.5f, y0); p.lineTo (x0 + w * 0.5f, y1); p.lineTo (x1, y0); break;
            default:
            {
                const float lv[] = { 0.3f, 0.9f, 0.1f, 0.65f, 0.45f };
                p.startNewSubPath (x0, y0 + lv[0] * r.getHeight());
                for (int i = 0; i < 5; ++i)
                {
                    const float xa = x0 + w * (float) i / 5.0f, xb = x0 + w * (float) (i + 1) / 5.0f;
                    const float yy = y0 + lv[i] * r.getHeight();
                    p.lineTo (xa, yy);
                    p.lineTo (xb, yy);
                }
                break;
            }
        }
    }
    else if (icons == Icons::filters)
    {
        switch (index)
        {
            case 0: // low-pass
                p.startNewSubPath (x0, ym - 2.0f); p.lineTo (x0 + w * 0.55f, ym - 2.0f);
                p.quadraticTo (x0 + w * 0.7f, y0 - 2.0f, x0 + w * 0.78f, ym); p.lineTo (x1, y1);
                break;
            case 1: // high-pass
                p.startNewSubPath (x0, y1); p.lineTo (x0 + w * 0.22f, ym);
                p.quadraticTo (x0 + w * 0.3f, y0 - 2.0f, x0 + w * 0.45f, ym - 2.0f); p.lineTo (x1, ym - 2.0f);
                break;
            default: // band-pass
                p.startNewSubPath (x0, y1); p.quadraticTo (x0 + w * 0.5f, y0 - 6.0f, x1, y1);
                break;
        }
    }
    g.setColour (c);
    g.strokePath (p, PathStrokeType (1.6f, PathStrokeType::mitered, PathStrokeType::square));
}

void SegmentSelector::paint (Graphics& g)
{
    const auto all = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (Colour (0xe00b0822));
    g.fillRoundedRectangle (all, 3.0f);

    for (int i = 0; i < labels.size(); ++i)
    {
        auto r = segment (i).reduced (1.5f);
        const bool on = i == selected, over = i == hover;
        if (on)
        {
            g.setColour (col::acid.withAlpha (0.16f));
            g.fillRoundedRectangle (r, 2.0f);
            g.setColour (col::acid);
            g.drawRoundedRectangle (r, 2.0f, 1.0f);
        }
        else if (over)
        {
            g.setColour (col::violet.withAlpha (0.18f));
            g.fillRoundedRectangle (r, 2.0f);
        }

        const auto c = on ? col::acid : (over ? col::text : col::textDim);
        if (icons != Icons::none)
        {
            const bool withText = vertical && r.getWidth() >= 60.0f;
            auto ir = withText ? r.removeFromLeft (r.getWidth() * 0.55f) : r;
            drawIcon (g, i, ir.withSizeKeepingCentre (jmin (24.0f, ir.getWidth() - 8.0f), jmin (11.0f, ir.getHeight() - 8.0f)), c);
            if (withText)
            {
                g.setFont (mono (11.0f));
                g.setColour (c);
                g.drawText (labels[i], r, Justification::centredLeft, false);
            }
        }
        else
        {
            g.setFont (mono (jmin (11.5f, r.getHeight() * 0.58f)));
            g.setColour (c);
            g.drawText (labels[i], r, Justification::centred, false);
        }

        if (i > 0 && ! on && i - 1 != selected)
        {
            g.setColour (col::edgeDim.withAlpha (0.5f));
            const auto s = segment (i);
            if (vertical) g.fillRect (s.getX() + 4.0f, s.getY(), s.getWidth() - 8.0f, 1.0f);
            else          g.fillRect (s.getX(), s.getY() + 4.0f, 1.0f, s.getHeight() - 8.0f);
        }
    }
    g.setColour (col::edgeDim);
    g.drawRoundedRectangle (all, 3.0f, 1.0f);
}

// =============================================================================
MatrixSlider::MatrixSlider (CorrottiBitcrushProcessor& p, int pid)
{
    slider.setSliderStyle (Slider::LinearBar);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setSliderSnapsToMousePosition (false);
    slider.setMouseDragSensitivity (200);
    slider.getProperties().set ("bipolar", true);
    slider.setTooltip (tooltipFor (pid));
    addAndMakeVisible (slider);
    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, spec (pid).id, slider);
    setDefaultOnDoubleClick (slider, p, pid);
}

} // namespace corrotti::ui
