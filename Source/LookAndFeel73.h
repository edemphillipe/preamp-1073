#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace Colours73
{
    const juce::Colour panelTop    { 0xff6b8096 };   // grey-blue module front
    const juce::Colour panelBottom { 0xff566a7e };
    const juce::Colour engrave     { 0xfff2f0e6 };   // white panel legends
    const juce::Colour lineLegend  { 0xfff0c86a };   // amber legends for LINE positions
    const juce::Colour knobRed     { 0xffc0262d };
    const juce::Colour knobGrey    { 0xff8d9399 };
    const juce::Colour knobBlue    { 0xff7d9cbc };
    const juce::Colour ringDark    { 0xff3a3f45 };
    const juce::Colour lampRed     { 0xffff3b2f };
    const juce::Colour lampAmber   { 0xffffb22e };
}

// Draws the knobs and push-buttons. Each slider/button selects its look with the
// "style" component property: red, grey, blue, ring (sliders) / lampRed, lampAmber (buttons).
class LookAndFeel73 : public juce::LookAndFeel_V4
{
public:
    LookAndFeel73();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;

    static void drawKnobCap (juce::Graphics&, juce::Rectangle<float> r, juce::Colour base,
                             float angle, bool skirt);
    static void drawScrew (juce::Graphics&, juce::Point<float> c, float radius, float slotAngle);
};
