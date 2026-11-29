#include "LookAndFeel73.h"

using namespace juce;

LookAndFeel73::LookAndFeel73()
{
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
}

void LookAndFeel73::drawKnobCap (Graphics& g, Rectangle<float> r, Colour base, float angle, bool skirt)
{
    const auto c = r.getCentre();
    const float rad = r.getWidth() * 0.5f;

    // drop shadow
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (r.translated (rad * 0.06f, rad * 0.10f));

    if (skirt)
    {
        // dark fluted skirt
        ColourGradient sk (base.darker (0.9f), c.x, c.y - rad, base.darker (2.2f), c.x, c.y + rad, false);
        g.setGradientFill (sk);
        g.fillEllipse (r);

        g.setColour (Colours::black.withAlpha (0.25f));
        for (int i = 0; i < 36; ++i)
        {
            const float a = MathConstants<float>::twoPi * (float) i / 36.0f;
            g.drawLine (c.x + std::sin (a) * rad * 0.80f, c.y - std::cos (a) * rad * 0.80f,
                        c.x + std::sin (a) * rad * 0.98f, c.y - std::cos (a) * rad * 0.98f, 1.0f);
        }
        r = r.reduced (rad * 0.18f);
    }

    const float capR = r.getWidth() * 0.5f;
    ColourGradient cap (base.brighter (0.45f), c.x - capR * 0.5f, c.y - capR * 0.7f,
                        base.darker (0.55f), c.x + capR * 0.5f, c.y + capR * 0.9f, true);
    g.setGradientFill (cap);
    g.fillEllipse (r);

    g.setColour (Colours::black.withAlpha (0.45f));
    g.drawEllipse (r, 1.0f);

    // top highlight
    g.setColour (Colours::white.withAlpha (0.12f));
    g.fillEllipse (r.reduced (capR * 0.25f).translated (-capR * 0.12f, -capR * 0.18f));

    // pointer line
    const float inner = skirt ? capR * 0.15f : capR * 0.25f;
    const float outer = skirt ? rad * 0.97f : capR * 0.92f;
    Path p;
    p.startNewSubPath (c.x + std::sin (angle) * inner, c.y - std::cos (angle) * inner);
    p.lineTo (c.x + std::sin (angle) * outer, c.y - std::cos (angle) * outer);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.strokePath (p, PathStrokeType (jmax (3.0f, rad * 0.09f), PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Colour (0xfff7f3e8));
    g.strokePath (p, PathStrokeType (jmax (1.8f, rad * 0.055f), PathStrokeType::curved, PathStrokeType::rounded));
}

void LookAndFeel73::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                      float startAngle, float endAngle, Slider& s)
{
    const auto style = s.getProperties()["style"].toString();
    const float angle = startAngle + pos * (endAngle - startAngle);
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    r = r.withSizeKeepingCentre (jmin (r.getWidth(), r.getHeight()), jmin (r.getWidth(), r.getHeight()));
    r = r.reduced (r.getWidth() * 0.05f);   // room for the drop shadow

    if (style == "ring")
    {
        // outer frequency selector of a concentric pair: dark ring with a pointer tab
        const auto c = r.getCentre();
        const float rad = r.getWidth() * 0.5f;

        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillEllipse (r.translated (2.0f, 3.5f));

        ColourGradient grad (Colour (0xff60666d), c.x, c.y - rad, Colour (0xff24282c), c.x, c.y + rad, false);
        g.setGradientFill (grad);
        g.fillEllipse (r);

        g.setColour (Colours::black.withAlpha (0.3f));
        for (int i = 0; i < 48; ++i)
        {
            const float a = MathConstants<float>::twoPi * (float) i / 48.0f;
            g.drawLine (c.x + std::sin (a) * rad * 0.82f, c.y - std::cos (a) * rad * 0.82f,
                        c.x + std::sin (a) * rad * 0.98f, c.y - std::cos (a) * rad * 0.98f, 1.2f);
        }

        // pointer tab
        Path tab;
        tab.addRoundedRectangle (-rad * 0.07f, -rad * 1.02f, rad * 0.14f, rad * 0.34f, rad * 0.04f);
        tab.applyTransform (AffineTransform::rotation (angle).translated (c));
        g.setColour (Colour (0xfff7f3e8));
        g.fillPath (tab);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.strokePath (tab, PathStrokeType (1.0f));
        return;
    }

    if (style == "red")       drawKnobCap (g, r, Colours73::knobRed, angle, true);
    else if (style == "blue") drawKnobCap (g, r, Colours73::knobBlue, angle, false);
    else                      drawKnobCap (g, r, Colours73::knobGrey, angle, true);
}

void LookAndFeel73::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    if (b.getProperties()["style"].toString() == "flat")
    {
        auto fr = b.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (Colour (down ? 0xff111316 : (highlighted ? 0xff2c3137 : 0xff1d2024)));
        g.fillRoundedRectangle (fr, 3.0f);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.drawRoundedRectangle (fr, 3.0f, 1.0f);
        return;
    }

    auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    const bool on = b.getToggleState();
    const Colour lamp = b.getProperties()["style"].toString() == "lampAmber" ? Colours73::lampAmber
                                                                             : Colours73::lampRed;

    // bezel
    g.setColour (Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (r.translated (1.0f, 2.0f), 3.0f);
    g.setColour (Colour (0xff2b2f33));
    g.fillRoundedRectangle (r, 3.0f);

    // cap (sinks a little when pressed in)
    auto cap = r.reduced (3.0f).translated (0.0f, on || down ? 1.0f : 0.0f);
    ColourGradient grad (Colour (0xffe9e4d6), cap.getX(), cap.getY(), Colour (0xffb7b1a2), cap.getX(), cap.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (cap, 2.0f);
    if (highlighted)
    {
        g.setColour (Colours::white.withAlpha (0.12f));
        g.fillRoundedRectangle (cap, 2.0f);
    }

    // lamp
    const float lr = jmin (cap.getWidth(), cap.getHeight()) * 0.22f;
    const auto lc = cap.getCentre();
    if (on)
    {
        g.setColour (lamp.withAlpha (0.35f));
        g.fillEllipse (lc.x - lr * 2.2f, lc.y - lr * 2.2f, lr * 4.4f, lr * 4.4f);
    }
    g.setColour (on ? lamp : lamp.darker (2.5f).withSaturation (0.4f));
    g.fillEllipse (lc.x - lr, lc.y - lr, lr * 2, lr * 2);
    g.setColour (Colours::black.withAlpha (0.4f));
    g.drawEllipse (lc.x - lr, lc.y - lr, lr * 2, lr * 2, 0.8f);
}

void LookAndFeel73::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    if (b.getProperties()["style"].toString() != "flat")
        return;
    g.setFont (FontOptions (10.0f, Font::bold));
    g.setColour (Colour (0xfff2f0e6));
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred);
}

Font LookAndFeel73::getComboBoxFont (ComboBox&) { return Font (FontOptions (12.0f, Font::bold)); }

void LookAndFeel73::drawScrew (Graphics& g, Point<float> c, float radius, float slotAngle)
{
    ColourGradient grad (Colour (0xffd9dcdf), c.x - radius, c.y - radius, Colour (0xff6d7277), c.x + radius, c.y + radius, false);
    g.setGradientFill (grad);
    g.fillEllipse (c.x - radius, c.y - radius, radius * 2, radius * 2);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawEllipse (c.x - radius, c.y - radius, radius * 2, radius * 2, 0.8f);
    Path slot;
    slot.addRectangle (-radius * 0.8f, -radius * 0.12f, radius * 1.6f, radius * 0.24f);
    slot.applyTransform (AffineTransform::rotation (slotAngle).translated (c));
    g.setColour (Colour (0xff33373b));
    g.fillPath (slot);
}
