#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <map>

namespace Colours73
{
    const juce::Colour panelTop    { 0xff75889a };   // grey-blue painted steel
    const juce::Colour panelBottom { 0xff5f7285 };
    const juce::Colour engrave     { 0xfff4f1e8 };   // white silk-screen legends
    const juce::Colour lineLegend  { 0xfff3c46b };   // amber legends for LINE positions
    const juce::Colour knobRed     { 0xffb3121c };
    const juce::Colour knobGrey    { 0xff9aa1a8 };
    const juce::Colour knobBlue    { 0xff6f8fb3 };
    const juce::Colour lampRed     { 0xffff3b2f };
    const juce::Colour lampAmber   { 0xffffb22e };
    const juce::Colour vuFace      { 0xfff6e7b8 };
}

// Draws the knobs, switches and buttons. Each slider/button selects its look with the
// "style" component property:
//   sliders: red (gain), grey (skirted knob), blue (small EQ gain knob), ring (concentric outer)
//   buttons: lamp (illuminated push button), toggle (bat-handle toggle switch), flat (preset bar)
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
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;

    static void drawScrew (juce::Graphics&, juce::Point<float> c, float radius, float slotAngle);

    // Photo-real rendered assets (see tools/render). Knob strips hold one square frame per
    // position; the knob fills kKnobFill of the frame width.
    static constexpr float kKnobFill = 0.80f;
    const juce::Image& getPanelImage() const { return panelImage; }

private:
    struct Strip { juce::Image image; int frames = 0; };
    std::map<juce::String, Strip> strips;
    juce::Image panelImage, faderImage, buttonOn, buttonOff;

    static void drawSoftShadow (juce::Graphics&, juce::Rectangle<float> r, float strength);
    static void drawKnurledSkirt (juce::Graphics&, juce::Rectangle<float> r, juce::Colour base, int ridges);
    static void drawCap (juce::Graphics&, juce::Rectangle<float> r, juce::Colour base, bool glossy);
    static void drawPointer (juce::Graphics&, juce::Point<float> c, float angle, float from, float to, float width);
    static void drawToggle (juce::Graphics&, juce::Rectangle<float> r, bool up, bool highlighted);
    static void drawToggleH (juce::Graphics&, juce::Rectangle<float> r, bool right);
    static void drawPointerKnob (juce::Graphics&, juce::Rectangle<float> r, juce::Colour base, float angle);
    static void drawCreamButton (juce::Graphics&, juce::Rectangle<float> r, bool on, bool down, bool highlighted);
    static void drawLampButton (juce::Graphics&, juce::Rectangle<float> r, bool on, bool down, bool highlighted, juce::Colour lamp);
};
