#include "LookAndFeel73.h"

using namespace juce;

namespace
{
    constexpr float lightAngle = -0.75f;   // light comes from the top-left (radians, clockwise from up)

    // brightness factor for a surface facing 'angle' (0 = up, clockwise)
    float facing (float angle) { return 0.5f + 0.5f * std::cos (angle - lightAngle); }

    Point<float> polar (Point<float> c, float r, float a) { return { c.x + std::sin (a) * r, c.y - std::cos (a) * r }; }
}

LookAndFeel73::LookAndFeel73()
{
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (PopupMenu::backgroundColourId, Colour (0xff1b1e22));
    setColour (PopupMenu::textColourId, Colour (0xffe9e6dc));
    setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff8a1d22));
    setColour (PopupMenu::headerTextColourId, Colour (0xfff3c46b));
}

//==============================================================================
void LookAndFeel73::drawSoftShadow (Graphics& g, Rectangle<float> r, float strength)
{
    Path p; p.addEllipse (r);
    DropShadow (Colours::black.withAlpha (0.55f * strength), roundToInt (r.getWidth() * 0.16f), { 0, roundToInt (r.getWidth() * 0.07f) })
        .drawForPath (g, p);
    DropShadow (Colours::black.withAlpha (0.45f * strength), roundToInt (r.getWidth() * 0.04f), { 0, roundToInt (r.getWidth() * 0.02f) })
        .drawForPath (g, p);
}

void LookAndFeel73::drawKnurledSkirt (Graphics& g, Rectangle<float> r, Colour base, int ridges)
{
    const auto c = r.getCentre();
    const float rad = r.getWidth() * 0.5f;

    // angular shading = metal lit from the top-left
    constexpr int slices = 144;
    for (int i = 0; i < slices; ++i)
    {
        const float a0 = MathConstants<float>::twoPi * (float) i / slices;
        const float a1 = MathConstants<float>::twoPi * (float) (i + 1) / slices + 0.01f;
        Path wedge;
        wedge.addPieSegment (r, a0, a1, 0.0f);
        const float b = facing (a0);
        g.setColour (base.darker (1.1f).interpolatedWith (base.brighter (0.5f), b));
        g.fillPath (wedge);
    }

    // knurling: fine alternating ridges on the outer band
    for (int i = 0; i < ridges; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / (float) ridges;
        const float b = facing (a);
        g.setColour (Colours::black.withAlpha (0.28f + 0.1f * (1.0f - b)));
        g.drawLine (Line<float> (polar (c, rad * 0.80f, a), polar (c, rad * 0.995f, a)), jmax (0.8f, rad * 0.022f));
        g.setColour (Colours::white.withAlpha (0.10f * b));
        g.drawLine (Line<float> (polar (c, rad * 0.80f, a + 0.02f), polar (c, rad * 0.995f, a + 0.02f)), jmax (0.5f, rad * 0.012f));
    }

    // bevel ring
    g.setColour (Colours::black.withAlpha (0.55f));
    g.drawEllipse (r, 1.0f);
    ColourGradient rim (Colours::white.withAlpha (0.35f), c.x - rad, c.y - rad, Colours::transparentWhite, c.x, c.y, false);
    g.setGradientFill (rim);
    g.drawEllipse (r.reduced (0.8f), 1.0f);
}

void LookAndFeel73::drawCap (Graphics& g, Rectangle<float> r, Colour base, bool glossy)
{
    const auto c = r.getCentre();
    const float rad = r.getWidth() * 0.5f;

    // body: dome shading
    ColourGradient body (base.brighter (glossy ? 0.55f : 0.35f), c.x - rad * 0.45f, c.y - rad * 0.55f,
                         base.darker (glossy ? 0.9f : 0.7f), c.x + rad * 0.7f, c.y + rad * 0.9f, true);
    g.setGradientFill (body);
    g.fillEllipse (r);

    // edge darkening for depth
    ColourGradient edge (Colours::transparentBlack, c.x, c.y, Colours::black.withAlpha (0.35f), c.x + rad, c.y, true);
    edge.addColour (0.75, Colours::transparentBlack);
    g.setGradientFill (edge);
    g.fillEllipse (r);

    // spun-metal / moulded concentric texture on the flat top
    for (float k = 0.2f; k < 0.95f; k += 0.075f)
    {
        g.setColour ((((int) (k * 100.0f)) % 2 == 0 ? Colours::white : Colours::black).withAlpha (0.035f));
        g.drawEllipse (r.reduced (rad * (1.0f - k)), 0.7f);
    }

    // specular highlight
    auto spec = Rectangle<float> (rad * (glossy ? 1.1f : 0.9f), rad * (glossy ? 0.7f : 0.55f))
                    .withCentre (c.translated (-rad * 0.28f, -rad * 0.42f));
    ColourGradient sg (Colours::white.withAlpha (glossy ? 0.55f : 0.28f), spec.getCentreX(), spec.getCentreY(),
                       Colours::transparentWhite, spec.getRight(), spec.getBottom(), true);
    g.setGradientFill (sg);
    g.fillEllipse (spec);

    // crisp outline
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawEllipse (r, 0.9f);
    g.setColour (Colours::white.withAlpha (0.18f));
    g.drawEllipse (r.reduced (1.2f).translated (0, 0.6f), 0.6f);
}

void LookAndFeel73::drawPointer (Graphics& g, Point<float> c, float angle, float from, float to, float width)
{
    Path p;
    p.startNewSubPath (polar (c, from, angle));
    p.lineTo (polar (c, to, angle));
    // engraved groove + white fill
    g.setColour (Colours::black.withAlpha (0.6f));
    g.strokePath (p, PathStrokeType (width * 1.7f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Colour (0xfffaf7ee));
    g.strokePath (p, PathStrokeType (width, PathStrokeType::curved, PathStrokeType::rounded));
}

//==============================================================================
void LookAndFeel73::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                      float startAngle, float endAngle, Slider& s)
{
    const auto style = s.getProperties()["style"].toString();
    const float angle = startAngle + pos * (endAngle - startAngle);
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    r = r.withSizeKeepingCentre (jmin (r.getWidth(), r.getHeight()), jmin (r.getWidth(), r.getHeight()));
    r = r.reduced (r.getWidth() * 0.09f);   // room for the shadow
    const auto c = r.getCentre();
    const float rad = r.getWidth() * 0.5f;

    if (style == "ring")
    {
        // outer frequency selector of a concentric pair: dark knurled ring with a white index tab
        drawSoftShadow (g, r, 1.0f);
        drawKnurledSkirt (g, r, Colour (0xff4a5057), 72);
        Path tab;
        tab.addRoundedRectangle (-rad * 0.06f, -rad * 0.99f, rad * 0.12f, rad * 0.30f, rad * 0.03f);
        tab.applyTransform (AffineTransform::rotation (angle).translated (c));
        g.setColour (Colour (0xfffaf7ee));
        g.fillPath (tab);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.strokePath (tab, PathStrokeType (0.8f));
        return;
    }

    if (style == "red")
    {
        // big gain switch: dark knurled skirt + glossy red cap
        drawSoftShadow (g, r, 1.2f);
        drawKnurledSkirt (g, r, Colour (0xff2c2f33), 90);
        drawPointer (g, c, angle, rad * 0.80f, rad * 0.98f, jmax (2.0f, rad * 0.045f));
        const auto cap = r.reduced (rad * 0.21f);
        drawSoftShadow (g, cap, 0.6f);
        drawCap (g, cap, Colours73::knobRed, true);
        drawPointer (g, c, angle, rad * 0.18f, rad * 0.74f, jmax (2.0f, rad * 0.05f));
        return;
    }

    if (style == "blue")
    {
        // small EQ gain knob (sits on top of a ring or on its own)
        drawSoftShadow (g, r, 0.9f);
        drawCap (g, r, Colours73::knobBlue, false);
        drawPointer (g, c, angle, rad * 0.22f, rad * 0.9f, jmax (1.6f, rad * 0.07f));
        return;
    }

    // grey skirted knob
    drawSoftShadow (g, r, 1.0f);
    drawKnurledSkirt (g, r, Colour (0xff3a3e43), 60);
    drawPointer (g, c, angle, rad * 0.78f, rad * 0.98f, jmax (1.6f, rad * 0.05f));
    const auto cap = r.reduced (rad * 0.24f);
    drawCap (g, cap, Colours73::knobGrey, false);
    drawPointer (g, c, angle, rad * 0.15f, rad * 0.7f, jmax (1.6f, rad * 0.06f));
}

//==============================================================================
void LookAndFeel73::drawToggle (Graphics& g, Rectangle<float> r, bool up, bool highlighted)
{
    const auto c = r.getCentre();
    const float s = jmin (r.getWidth(), r.getHeight());

    // chrome hex nut
    Path nut;
    for (int i = 0; i < 6; ++i)
    {
        const auto p = polar (c, s * 0.24f, MathConstants<float>::pi / 6.0f + MathConstants<float>::twoPi * (float) i / 6.0f);
        if (i == 0) nut.startNewSubPath (p); else nut.lineTo (p);
    }
    nut.closeSubPath();
    DropShadow (Colours::black.withAlpha (0.5f), 6, { 0, 2 }).drawForPath (g, nut);
    ColourGradient ng (Colour (0xfff2f4f6), c.x - s * 0.2f, c.y - s * 0.2f, Colour (0xff6c7278), c.x + s * 0.2f, c.y + s * 0.25f, false);
    g.setGradientFill (ng);
    g.fillPath (nut);
    g.setColour (Colours::black.withAlpha (0.45f));
    g.strokePath (nut, PathStrokeType (0.7f));

    // bushing
    const auto bush = Rectangle<float> (s * 0.26f, s * 0.26f).withCentre (c);
    ColourGradient bg (Colour (0xff4a4f55), bush.getX(), bush.getY(), Colour (0xff15171a), bush.getRight(), bush.getBottom(), false);
    g.setGradientFill (bg);
    g.fillEllipse (bush);

    // bat handle (tapered lever seen in perspective)
    const float dir = up ? -1.0f : 1.0f;
    const float len = s * 0.44f;
    const auto tip = c.translated (0, dir * len);
    Path lever;
    lever.startNewSubPath (c.translated (-s * 0.06f, 0));
    lever.lineTo (tip.translated (-s * 0.085f, 0));
    lever.lineTo (tip.translated (s * 0.085f, 0));
    lever.lineTo (c.translated (s * 0.06f, 0));
    lever.closeSubPath();
    lever.addEllipse (Rectangle<float> (s * 0.2f, s * 0.13f).withCentre (tip));

    Path shadow (lever);
    shadow.applyTransform (AffineTransform::translation (s * 0.05f, s * 0.07f));
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillPath (shadow);

    ColourGradient lg (Colour (0xff70767c), c.x - s * 0.09f, 0, Colour (0xff3b4045), c.x + s * 0.09f, 0, false);
    lg.addColour (0.35, Colour (0xfffafbfc));
    lg.addColour (0.55, Colour (0xffc9ced3));
    g.setGradientFill (lg);
    g.fillPath (lever);
    g.setColour (Colours::black.withAlpha (0.4f));
    g.strokePath (lever, PathStrokeType (0.6f));

    if (highlighted)
    {
        g.setColour (Colours::white.withAlpha (0.08f));
        g.fillEllipse (r.reduced (s * 0.05f));
    }
}

void LookAndFeel73::drawLampButton (Graphics& g, Rectangle<float> r, bool on, bool down, bool highlighted, Colour lamp)
{
    const float sz = jmin (r.getWidth(), r.getHeight()) * 0.62f;   // leave room for the glow
    r = r.withSizeKeepingCentre (sz, sz);
    const auto c = r.getCentre();
    const float rad = r.getWidth() * 0.5f;

    // chrome bezel
    Path bezel; bezel.addEllipse (r);
    DropShadow (Colours::black.withAlpha (0.55f), roundToInt (rad * 0.35f), { 0, roundToInt (rad * 0.12f) }).drawForPath (g, bezel);
    ColourGradient bg (Colour (0xfff0f2f4), r.getX(), r.getY(), Colour (0xff5b6066), r.getRight(), r.getBottom(), false);
    g.setGradientFill (bg);
    g.fillEllipse (r);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawEllipse (r, 0.8f);

    // lens
    auto lens = r.reduced (rad * 0.22f).translated (0, down ? 0.8f : 0.0f);
    const Colour lit = on ? lamp : lamp.darker (2.2f).withSaturation (0.5f);
    if (on)
    {
        ColourGradient glow (lamp.withAlpha (0.55f), c.x, c.y, lamp.withAlpha (0.0f), c.x + rad * 1.6f, c.y, true);
        g.setGradientFill (glow);
        g.fillEllipse (r.expanded (rad * 0.55f));
    }
    ColourGradient lg (lit.brighter (on ? 0.9f : 0.2f), lens.getCentreX(), lens.getCentreY() - lens.getHeight() * 0.1f,
                       lit.darker (0.6f), lens.getRight(), lens.getBottom(), true);
    g.setGradientFill (lg);
    g.fillEllipse (lens);
    g.setColour (Colours::black.withAlpha (0.55f));
    g.drawEllipse (lens, 0.8f);
    // glass reflection
    g.setColour (Colours::white.withAlpha (0.45f));
    g.fillEllipse (Rectangle<float> (lens.getWidth() * 0.45f, lens.getHeight() * 0.25f)
                       .withCentre ({ lens.getCentreX() - lens.getWidth() * 0.12f, lens.getY() + lens.getHeight() * 0.25f }));
    if (highlighted)
    {
        g.setColour (Colours::white.withAlpha (0.08f));
        g.fillEllipse (lens);
    }
}

void LookAndFeel73::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    const auto style = b.getProperties()["style"].toString();
    auto r = b.getLocalBounds().toFloat();

    if (style == "flat")
    {
        auto fr = r.reduced (0.5f);
        ColourGradient fg (Colour (down ? 0xff15171a : (highlighted ? 0xff31363c : 0xff26292e)), fr.getX(), fr.getY(),
                           Colour (0xff17191c), fr.getX(), fr.getBottom(), false);
        g.setGradientFill (fg);
        g.fillRoundedRectangle (fr, 4.0f);
        g.setColour (Colours::white.withAlpha (0.08f));
        g.drawHorizontalLine ((int) fr.getY() + 1, fr.getX() + 3, fr.getRight() - 3);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.drawRoundedRectangle (fr, 4.0f, 1.0f);
        return;
    }

    if (style == "toggle")
    {
        drawToggle (g, r, b.getToggleState(), highlighted);
        return;
    }

    drawLampButton (g, r, b.getToggleState(), down, highlighted, Colours73::lampRed);
}

void LookAndFeel73::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    if (b.getProperties()["style"].toString() != "flat")
        return;
    g.setFont (FontOptions (10.0f, Font::bold));
    g.setColour (Colour (0xffe9e6dc));
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred);
}

Font LookAndFeel73::getComboBoxFont (ComboBox&) { return Font (FontOptions (12.5f, Font::bold)); }

void LookAndFeel73::drawComboBox (Graphics& g, int width, int height, bool, int, int, int, int, ComboBox&)
{
    // dark display window with an amber read-out
    auto r = Rectangle<float> (0, 0, (float) width, (float) height).reduced (0.5f);
    g.setColour (Colour (0xff0d0f11));
    g.fillRoundedRectangle (r, 4.0f);
    ColourGradient sheen (Colours::white.withAlpha (0.06f), 0, r.getY(), Colours::transparentWhite, 0, r.getCentreY(), false);
    g.setGradientFill (sheen);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (Colours::black.withAlpha (0.8f));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);

    Path arrow;
    const float ax = (float) width - 14.0f, ay = (float) height * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (Colour (0xfff3c46b).withAlpha (0.8f));
    g.fillPath (arrow);
}

//==============================================================================
void LookAndFeel73::drawScrew (Graphics& g, Point<float> c, float radius, float slotAngle)
{
    // countersunk washer
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (c.x - radius * 1.25f, c.y - radius * 1.15f, radius * 2.5f, radius * 2.5f);
    ColourGradient wg (Colour (0xff4b5560), c.x - radius, c.y - radius, Colour (0xff9aa6b2), c.x + radius, c.y + radius, false);
    g.setGradientFill (wg);
    g.fillEllipse (c.x - radius * 1.15f, c.y - radius * 1.15f, radius * 2.3f, radius * 2.3f);

    ColourGradient grad (Colour (0xffeef0f2), c.x - radius, c.y - radius, Colour (0xff5d6267), c.x + radius, c.y + radius, false);
    g.setGradientFill (grad);
    g.fillEllipse (c.x - radius, c.y - radius, radius * 2, radius * 2);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawEllipse (c.x - radius, c.y - radius, radius * 2, radius * 2, 0.7f);

    // cross-head slot
    for (float a : { slotAngle, slotAngle + MathConstants<float>::halfPi })
    {
        Path slot;
        slot.addRoundedRectangle (-radius * 0.72f, -radius * 0.13f, radius * 1.44f, radius * 0.26f, radius * 0.08f);
        slot.applyTransform (AffineTransform::rotation (a).translated (c));
        g.setColour (Colour (0xff2b2e31));
        g.fillPath (slot);
    }
}
