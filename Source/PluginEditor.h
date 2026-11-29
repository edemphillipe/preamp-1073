#pragma once

#include "PluginProcessor.h"
#include "LookAndFeel73.h"

// Knob that only reacts to clicks inside its circle, so a small knob can sit
// on top of a bigger ring (concentric controls, like the hardware).
class RoundSlider : public juce::Slider
{
public:
    RoundSlider() { setSliderStyle (RotaryHorizontalVerticalDrag); setTextBoxStyle (NoTextBox, false, 0, 0); }

    bool hitTest (int x, int y) override
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        const float r = (float) juce::jmin (getWidth(), getHeight()) * 0.4f;   // rendered knob fills 80%
        return c.getDistanceFrom ({ (float) x, (float) y }) <= r;
    }
};

// Backlit analogue VU meter (0 VU = -18 dBFS RMS), with VU ballistics.
class LevelMeter : public juce::Component, private juce::Timer
{
public:
    explicit LevelMeter (Ruby73Processor& p) : proc (p) { startTimerHz (60); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    Ruby73Processor& proc;
    float needle = 0.0f;   // 0..1 position
};

// Preset bar: choose / step through / save / delete presets
class PresetBar : public juce::Component, private juce::Timer
{
public:
    explicit PresetBar (PresetManager&);
    void resized() override;

private:
    void timerCallback() override;
    void refreshList();
    void step (int delta);
    void choose (int itemId);
    void askSave();
    void askDelete();

    PresetManager& presets;
    juce::ComboBox box;
    juce::TextButton prev { "<" }, next { ">" }, save { "SALVAR" }, del { "APAGAR" }, size { "TAM" };

public:
    std::function<void (float)> onScaleChosen;   // window size chosen in the TAM menu

private:
    juce::StringArray userNames;
    juce::String shownName;
    std::unique_ptr<juce::AlertWindow> dialog;

    static constexpr int userIdOffset = 1000;
};

// Everything is laid out on a fixed-size panel which the editor scales.
class Panel : public juce::Component
{
public:
    static constexpr int baseWidth = 460, baseHeight = 940;

    explicit Panel (Ruby73Processor&);
    ~Panel() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    PresetBar& getPresetBar() { return presetBar; }

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void setupSlider (RoundSlider&, const juce::String& style, double rotaryDegrees);
    void drawDots (juce::Graphics&, juce::Point<float> centre, float radius, int count, double rotaryDegrees, float dotSize);
    void drawScale (juce::Graphics&, juce::Point<float> centre, float radius, const juce::StringArray& labels,
                    double rotaryDegrees, juce::Colour colour, float fontSize, int firstIndex = 0, int totalSteps = -1);

    Ruby73Processor& proc;
    LookAndFeel73 lnf;
    juce::Image texture;   // painted-steel grain, generated once

    RoundSlider gain, hpf, lowFreq, lowGain, midFreq, midGain, highGain;
    juce::Slider trim { juce::Slider::LinearVertical, juce::Slider::NoTextBox };
    juce::TextButton eqIn { "EQ" }, phase { "PHASE" }, impedance { "IMP" };
    LevelMeter meter;
    PresetBar presetBar;

    std::vector<std::unique_ptr<SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<ButtonAttachment>> buttonAttachments;
};

class Ruby73Editor : public juce::AudioProcessorEditor
{
public:
    explicit Ruby73Editor (Ruby73Processor&);
    void resized() override;

    static constexpr float defaultScale = 0.72f, minScale = 0.5f, maxScale = 1.6f;

private:
    Ruby73Processor& proc;
    Panel panel;
};
