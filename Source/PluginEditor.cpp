#include "PluginEditor.h"

using namespace juce;

namespace Layout
{
    // all in base panel coordinates (360 x 820)
    constexpr float cx = 180.0f;

    const Point<float> gain     { cx, 172.0f };   constexpr float gainD = 112.0f;
    constexpr float buttonsY = 302.0f;
    const Point<float> phase    {  85.0f, buttonsY };
    const Point<float> imp      { cx,     buttonsY };
    const Point<float> eqIn     { 275.0f, buttonsY };
    const Point<float> high     { cx, 398.0f };   constexpr float highD = 58.0f;
    const Point<float> mid      { cx, 528.0f };   constexpr float ringD = 106.0f, innerD = 56.0f;
    const Point<float> low      { cx, 662.0f };
    const Point<float> hpf      {  78.0f, 762.0f }; constexpr float smallD = 48.0f;
    const Point<float> trim     { 282.0f, 762.0f };
    const Rectangle<float> meter { 126.0f, 736.0f, 108.0f, 56.0f };

    constexpr double gainSpan = 300.0, eqGainSpan = 280.0, ringSpan = 240.0, hpfSpan = 240.0, trimSpan = 280.0;
}

static Rectangle<int> square (Point<float> c, float d)
{
    return Rectangle<float> (d, d).withCentre (c).getSmallestIntegerContainer();
}

//==============================================================================
namespace
{
    // VU scale marks (in VU) and their needle positions: voltage-linear like a real VU
    float vuToPos (float vu)
    {
        const float lo = std::pow (10.0f, -20.0f / 20.0f), hi = std::pow (10.0f, 3.0f / 20.0f);
        return jlimit (0.0f, 1.05f, (std::pow (10.0f, vu / 20.0f) - lo) / (hi - lo));
    }
}

void LevelMeter::timerCallback()
{
    const float rms = jmax (proc.meterL.exchange (0.0f), proc.meterR.exchange (0.0f));
    const float vu = Decibels::gainToDecibels (rms, -60.0f) + 18.0f;   // 0 VU = -18 dBFS
    const float target = rms > 0.0f ? vuToPos (vu) : 0.0f;
    needle += (target - needle) * 0.12f;   // ~300 ms integration at 60 Hz
    repaint();
}

void LevelMeter::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();

    // bezel
    g.setColour (Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (r.translated (0, 2), 5.0f);
    ColourGradient bez (Colour (0xff3a3f45), r.getX(), r.getY(), Colour (0xff0f1113), r.getX(), r.getBottom(), false);
    g.setGradientFill (bez);
    g.fillRoundedRectangle (r, 5.0f);

    // backlit face
    auto face = r.reduced (4.0f);
    ColourGradient fg (Colour (0xfffff3cf), face.getCentreX(), face.getY() + face.getHeight() * 0.3f,
                       Colour (0xffd9bf7a), face.getCentreX(), face.getBottom() + 10, true);
    g.setGradientFill (fg);
    g.fillRoundedRectangle (face, 3.0f);

    const Point<float> pivot { face.getCentreX(), face.getBottom() + face.getHeight() * 0.45f };
    const float arcR = face.getHeight() * 1.05f;
    const float span = 0.75f;   // radians each side
    auto posToAngle = [span] (float p) { return -span + 2.0f * span * p; };

    // scale arc: black, then red from 0 VU
    Path arcBlack, arcRed;
    arcBlack.addCentredArc (pivot.x, pivot.y, arcR, arcR, 0, posToAngle (0), posToAngle (vuToPos (0)), true);
    arcRed.addCentredArc (pivot.x, pivot.y, arcR, arcR, 0, posToAngle (vuToPos (0)), posToAngle (1), true);
    g.setColour (Colour (0xff1c1c1c)); g.strokePath (arcBlack, PathStrokeType (1.0f));
    g.setColour (Colour (0xffc0201b)); g.strokePath (arcRed, PathStrokeType (2.6f));

    g.setFont (FontOptions (7.5f, Font::bold));
    for (float vu : { -20.0f, -10.0f, -7.0f, -5.0f, -3.0f, -2.0f, -1.0f, 0.0f, 1.0f, 2.0f, 3.0f })
    {
        const float a = posToAngle (vuToPos (vu));
        const Point<float> dir { std::sin (a), -std::cos (a) };
        g.setColour (vu >= 0 ? Colour (0xffc0201b) : Colour (0xff1c1c1c));
        g.drawLine ({ pivot + dir * arcR, pivot + dir * (arcR + 4.0f) }, 1.0f);
        if (vu == -20.0f || vu == -10.0f || vu == -5.0f || vu == -3.0f || vu == 0.0f || vu == 3.0f)
            g.drawText (vu > 0 ? "+" + String ((int) vu) : String ((int) std::abs (vu)),
                        Rectangle<float> (18, 9).withCentre (pivot + dir * (arcR + 9.0f)), Justification::centred);
    }
    g.setColour (Colour (0xff1c1c1c));
    g.setFont (FontOptions (10.0f, Font::bold));
    g.drawText ("VU", face.withTrimmedTop (face.getHeight() * 0.5f), Justification::centred);

    // needle (clipped to the face)
    Graphics::ScopedSaveState clipNeedle (g);
    g.reduceClipRegion (face.toNearestInt());
    const float na = posToAngle (needle);
    const Point<float> nd { std::sin (na), -std::cos (na) };
    g.setColour (Colours::black.withAlpha (0.18f));
    g.drawLine ({ pivot.translated (2, 2), pivot.translated (2, 2) + nd * (arcR + 5.0f) }, 1.4f);
    g.setColour (Colour (0xff141414));
    g.drawLine ({ pivot, pivot + nd * (arcR + 5.0f) }, 1.2f);

    // glass reflection + inner shadow
    ColourGradient glass (Colours::white.withAlpha (0.35f), face.getX(), face.getY(), Colours::transparentWhite, face.getX(), face.getCentreY(), false);
    g.setGradientFill (glass);
    g.fillRoundedRectangle (face.withHeight (face.getHeight() * 0.45f), 3.0f);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (face, 3.0f, 1.2f);
}

//==============================================================================
PresetBar::PresetBar (PresetManager& pm) : presets (pm)
{
    for (auto* b : { &prev, &next, &save, &del })
    {
        b->getProperties().set ("style", "flat");
        addAndMakeVisible (*b);
    }
    prev.setTooltip ("Preset anterior");
    next.setTooltip ("Proximo preset");
    save.setTooltip ("Salvar as regulagens atuais como um preset seu");
    del.setTooltip ("Apagar o preset do usuario selecionado");

    box.setColour (ComboBox::backgroundColourId, Colour (0xff1d2024));
    box.setColour (ComboBox::textColourId, Colour (0xfff2f0e6));
    box.setColour (ComboBox::outlineColourId, Colours::black.withAlpha (0.5f));
    box.setColour (ComboBox::arrowColourId, Colour (0xfff2f0e6));
    box.setTextWhenNothingSelected ("Preset");
    box.onChange = [this] { if (box.getSelectedId() > 0) choose (box.getSelectedId()); };
    addAndMakeVisible (box);

    prev.onClick = [this] { step (-1); };
    next.onClick = [this] { step (1); };
    save.onClick = [this] { askSave(); };
    del.onClick = [this] { askDelete(); };

    refreshList();
    startTimerHz (4);
}

void PresetBar::resized()
{
    auto r = getLocalBounds();
    del.setBounds (r.removeFromRight (54));
    r.removeFromRight (3);
    save.setBounds (r.removeFromRight (54));
    r.removeFromRight (3);
    prev.setBounds (r.removeFromLeft (22));
    next.setBounds (r.removeFromRight (22));
    box.setBounds (r.reduced (3, 0));
}

void PresetBar::refreshList()
{
    userNames = presets.getUserPresetNames();
    box.clear (dontSendNotification);

    box.addSectionHeading ("FABRICA");
    const auto& factory = PresetManager::getFactoryPresets();
    for (int i = 0; i < (int) factory.size(); ++i)
        box.addItem (factory[(size_t) i].name, i + 1);

    if (! userNames.isEmpty())
    {
        box.addSeparator();
        box.addSectionHeading ("MEUS PRESETS");
        for (int i = 0; i < userNames.size(); ++i)
            box.addItem (userNames[i], userIdOffset + i);
    }

    shownName = presets.getCurrentName();
    box.setText (shownName, dontSendNotification);
}

void PresetBar::timerCallback()
{
    // follows changes made by the host (session reload, Logic presets, programs)
    if (presets.getCurrentName() != shownName)
    {
        shownName = presets.getCurrentName();
        box.setText (shownName, dontSendNotification);
    }
}

void PresetBar::choose (int itemId)
{
    if (itemId >= userIdOffset)
        presets.loadUser (userNames[itemId - userIdOffset]);
    else
        presets.loadFactory (itemId - 1);

    shownName = presets.getCurrentName();
    box.setText (shownName, dontSendNotification);
}

void PresetBar::step (int delta)
{
    // walk through factory + user presets as one list
    Array<int> ids;
    const auto& factory = PresetManager::getFactoryPresets();
    for (int i = 0; i < (int) factory.size(); ++i) ids.add (i + 1);
    for (int i = 0; i < userNames.size(); ++i) ids.add (userIdOffset + i);

    int current = -1;
    for (int i = 0; i < ids.size(); ++i)
    {
        const auto id = ids[i];
        const String name = id >= userIdOffset ? userNames[id - userIdOffset] : String (factory[(size_t) (id - 1)].name);
        if (name == presets.getCurrentName()) { current = i; break; }
    }

    const int nextIndex = current < 0 ? 0 : (current + delta + ids.size()) % ids.size();
    choose (ids[nextIndex]);
}

void PresetBar::askSave()
{
    dialog = std::make_unique<AlertWindow> ("Salvar preset", "Nome do preset:", MessageBoxIconType::NoIcon, this);
    const auto current = presets.getCurrentName();
    dialog->addTextEditor ("name", userNames.contains (current) ? current : String(), {});
    dialog->addButton ("Salvar", 1, KeyPress (KeyPress::returnKey));
    dialog->addButton ("Cancelar", 0, KeyPress (KeyPress::escapeKey));

    dialog->enterModalState (true, ModalCallbackFunction::create ([this] (int result)
    {
        if (result == 1 && dialog != nullptr)
        {
            const auto name = dialog->getTextEditorContents ("name");
            if (presets.saveUser (name))
                refreshList();
        }
        dialog.reset();
    }), false);
}

void PresetBar::askDelete()
{
    const auto name = presets.getCurrentName();
    if (! userNames.contains (name))
    {
        AlertWindow::showMessageBoxAsync (MessageBoxIconType::InfoIcon, "Apagar preset",
                                          "Presets de fabrica nao podem ser apagados. Escolha um dos seus presets.", "OK", this);
        return;
    }

    dialog = std::make_unique<AlertWindow> ("Apagar preset", "Apagar \"" + name + "\"?", MessageBoxIconType::WarningIcon, this);
    dialog->addButton ("Apagar", 1);
    dialog->addButton ("Cancelar", 0, KeyPress (KeyPress::escapeKey));
    dialog->enterModalState (true, ModalCallbackFunction::create ([this, name] (int result)
    {
        if (result == 1 && presets.deleteUser (name))
        {
            presets.loadFactory (0);
            refreshList();
        }
        dialog.reset();
    }), false);
}

//==============================================================================
Panel::Panel (Ruby73Processor& p) : proc (p), meter (p), presetBar (p.presets)
{
    addAndMakeVisible (presetBar);
    setLookAndFeel (&lnf);

    setupSlider (gain, "red", Layout::gainSpan);
    setupSlider (highGain, "blue", Layout::eqGainSpan);
    setupSlider (midFreq, "ring", Layout::ringSpan);
    setupSlider (midGain, "blue", Layout::eqGainSpan);
    setupSlider (lowFreq, "ring", Layout::ringSpan);
    setupSlider (lowGain, "blue", Layout::eqGainSpan);
    setupSlider (hpf, "grey", Layout::hpfSpan);
    setupSlider (trim, "grey", Layout::trimSpan);

    // stepped switches move one position per small drag
    for (auto* s : { &gain, &midFreq, &lowFreq, &hpf })
        s->setMouseDragSensitivity (180);

    for (auto* s : { &highGain, &midGain, &lowGain, &trim })
        s->setDoubleClickReturnValue (true, 0.0);

    auto attach = [this] (Slider& s, const char* id)
    { sliderAttachments.push_back (std::make_unique<SliderAttachment> (proc.apvts, id, s)); };

    attach (gain, ParamIDs::gain);
    attach (trim, ParamIDs::trim);
    attach (hpf, ParamIDs::hpf);
    attach (lowFreq, ParamIDs::lowFreq);
    attach (lowGain, ParamIDs::lowGain);
    attach (midFreq, ParamIDs::midFreq);
    attach (midGain, ParamIDs::midGain);
    attach (highGain, ParamIDs::highGain);

    for (auto* b : { &eqIn, &phase, &impedance })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }
    eqIn.getProperties().set ("style", "lamp");
    phase.getProperties().set ("style", "toggle");
    impedance.getProperties().set ("style", "toggle");
    eqIn.setTooltip ("EQ IN: liga/desliga o equalizador");
    phase.setTooltip ("PHASE: inverte a polaridade");
    impedance.setTooltip ("IMPEDANCE: para baixo = LO 300 ohms (mais encorpado), para cima = HI 1200 ohms (mais aberto)");

    buttonAttachments.push_back (std::make_unique<ButtonAttachment> (proc.apvts, ParamIDs::eqIn, eqIn));
    buttonAttachments.push_back (std::make_unique<ButtonAttachment> (proc.apvts, ParamIDs::phase, phase));
    buttonAttachments.push_back (std::make_unique<ButtonAttachment> (proc.apvts, ParamIDs::impedance, impedance));

    addAndMakeVisible (meter);
    setSize (baseWidth, baseHeight);
}

Panel::~Panel()
{
    setLookAndFeel (nullptr);
}

void Panel::setupSlider (RoundSlider& s, const String& style, double rotaryDegrees)
{
    const float half = degreesToRadians ((float) rotaryDegrees * 0.5f);
    s.setRotaryParameters (MathConstants<float>::twoPi - half, MathConstants<float>::twoPi + half, true);
    s.getProperties().set ("style", style);
    s.setPopupDisplayEnabled (true, true, this);
    addAndMakeVisible (s);
}

void Panel::resized()
{
    using namespace Layout;
    gain.setBounds (square (Layout::gain, gainD));
    highGain.setBounds (square (high, highD));
    // ring first, inner knob on top so it receives clicks in the middle
    midFreq.setBounds (square (mid, ringD));
    midGain.setBounds (square (mid, innerD));
    lowFreq.setBounds (square (low, ringD));
    lowGain.setBounds (square (low, innerD));
    hpf.setBounds (square (Layout::hpf, smallD));
    trim.setBounds (square (Layout::trim, smallD));

    auto btn = [] (Point<float> c) { return Rectangle<float> (46.0f, 46.0f).withCentre (c).getSmallestIntegerContainer(); };
    phase.setBounds (btn (Layout::phase));
    impedance.setBounds (btn (Layout::imp));
    eqIn.setBounds (Rectangle<float> (66.0f, 66.0f).withCentre (Layout::eqIn).getSmallestIntegerContainer());

    meter.setBounds (Layout::meter.getSmallestIntegerContainer());
    presetBar.setBounds (24, 66, 312, 22);

    // make sure inner knobs are above their rings
    midGain.toFront (false);
    lowGain.toFront (false);
}

void Panel::drawScale (Graphics& g, Point<float> c, float radius, const StringArray& labels,
                       double rotaryDegrees, Colour colour, float fontSize, int firstIndex, int totalSteps)
{
    if (totalSteps < 0) totalSteps = labels.size();
    g.setFont (FontOptions (fontSize, Font::bold));

    for (int i = 0; i < labels.size(); ++i)
    {
        const int idx = firstIndex + i;
        const float t = totalSteps > 1 ? (float) idx / (float) (totalSteps - 1) : 0.5f;
        const float a = degreesToRadians ((float) (-rotaryDegrees * 0.5 + rotaryDegrees * t));
        const Point<float> dir { std::sin (a), -std::cos (a) };

        // tick
        g.setColour (colour.withAlpha (0.9f));
        const auto t0 = c + dir * (radius - 12.0f), t1 = c + dir * (radius - 6.0f);
        g.drawLine ({ t0, t1 }, 1.4f);

        const auto p = c + dir * (radius + 3.0f);
        if (labels[i].isNotEmpty())
            g.drawText (labels[i], Rectangle<float> (34.0f, 14.0f).withCentre (p), Justification::centred);
    }
}

static void engraved (Graphics& g, const String& text, Rectangle<float> r, float size,
                      Justification j = Justification::centred, Colour c = Colours73::engrave)
{
    g.setFont (FontOptions (size, Font::bold));
    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawText (text, r.translated (0.0f, 1.0f), j);
    g.setColour (c);
    g.drawText (text, r, j);
}

void Panel::paint (Graphics& g)
{
    using namespace Layout;
    auto bounds = getLocalBounds().toFloat();

    // --- chassis + painted module front -------------------------------------------------
    ColourGradient chassis (Colour (0xff22262b), 0, 0, Colour (0xff0e1012), 0, bounds.getBottom(), false);
    g.setGradientFill (chassis);
    g.fillRect (bounds);

    auto face = bounds.reduced (5.0f);
    {
        Path facePath; facePath.addRoundedRectangle (face, 6.0f);
        DropShadow (Colours::black.withAlpha (0.8f), 10, { 0, 3 }).drawForPath (g, facePath);
    }
    ColourGradient grad (Colours73::panelTop, 0, face.getY(), Colours73::panelBottom, 0, face.getBottom(), false);
    grad.addColour (0.35, Colours73::panelTop.interpolatedWith (Colours73::panelBottom, 0.25f));
    g.setGradientFill (grad);
    g.fillRoundedRectangle (face, 6.0f);

    // powder-coat grain (generated once at 2x for crisp scaling)
    if (! texture.isValid())
    {
        texture = Image (Image::ARGB, baseWidth * 2, baseHeight * 2, true);
        Random rng (1073);
        Image::BitmapData px (texture, Image::BitmapData::writeOnly);
        for (int y = 0; y < texture.getHeight(); ++y)
            for (int x = 0; x < texture.getWidth(); ++x)
            {
                const float n = rng.nextFloat();
                px.setPixelColour (x, y, n > 0.5f ? Colours::white.withAlpha ((n - 0.5f) * 0.09f)
                                                  : Colours::black.withAlpha ((0.5f - n) * 0.12f));
            }
    }
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (face.toNearestInt());
        g.drawImage (texture, bounds, RectanglePlacement::stretchToFit);
    }

    // soft light falloff + bevelled edges
    ColourGradient light (Colours::white.withAlpha (0.10f), face.getX(), face.getY(), Colours::transparentWhite,
                          face.getCentreX(), face.getY() + 260.0f, false);
    g.setGradientFill (light);
    g.fillRoundedRectangle (face, 6.0f);
    g.setColour (Colours::white.withAlpha (0.22f));
    g.drawLine (face.getX() + 6, face.getY() + 0.8f, face.getRight() - 6, face.getY() + 0.8f, 1.0f);
    g.drawLine (face.getX() + 0.8f, face.getY() + 6, face.getX() + 0.8f, face.getBottom() - 6, 1.0f);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawLine (face.getX() + 6, face.getBottom() - 0.8f, face.getRight() - 6, face.getBottom() - 0.8f, 1.0f);
    g.drawLine (face.getRight() - 0.8f, face.getY() + 6, face.getRight() - 0.8f, face.getBottom() - 6, 1.0f);

    for (auto pt : { Point<float> { 22, 22 }, Point<float> { 338, 22 }, Point<float> { 22, 798 }, Point<float> { 338, 798 } })
        LookAndFeel73::drawScrew (g, pt, 6.5f, 0.35f);

    // --- name plate ------------------------------------------------------------------------
    {
        auto plate = Rectangle<float> (70, 14, 220, 44);
        Path pp; pp.addRoundedRectangle (plate, 4.0f);
        DropShadow (Colours::black.withAlpha (0.6f), 5, { 0, 2 }).drawForPath (g, pp);
        ColourGradient pg (Colour (0xff2a2e33), 0, plate.getY(), Colour (0xff121417), 0, plate.getBottom(), false);
        g.setGradientFill (pg);
        g.fillRoundedRectangle (plate, 4.0f);
        g.setColour (Colours::white.withAlpha (0.12f));
        g.drawLine (plate.getX() + 4, plate.getY() + 0.8f, plate.getRight() - 4, plate.getY() + 0.8f, 0.8f);
        g.setColour (Colours73::knobRed.brighter (0.3f));
        g.fillRect (plate.getX() + 40, plate.getY() + 27.0f, plate.getWidth() - 80, 1.2f);

        g.setColour (Colour (0xfff4f1e8));
        g.setFont (FontOptions (22.0f, Font::bold).withKerningFactor (0.12f));
        g.drawText ("RUBY 73", plate.withHeight (28).translated (0, 1), Justification::centred);
        g.setColour (Colour (0xffb9bcc0));
        g.setFont (FontOptions (8.0f, Font::bold).withKerningFactor (0.2f));
        g.drawText ("CLASS A MIC PRE  /  EQ", plate.withTrimmedTop (30).withTrimmedBottom (2), Justification::centred);
    }

    auto divider = [&] (float y)
    {
        g.setColour (Colours::black.withAlpha (0.25f));
        g.drawHorizontalLine ((int) y, 26.0f, 334.0f);
        g.setColour (Colours::white.withAlpha (0.15f));
        g.drawHorizontalLine ((int) y + 1, 26.0f, 334.0f);
    };

    // --- gain switch ----------------------------------------------------------------
    const float gainLabelR = gainD * 0.5f + 16.0f;
    drawScale (g, Layout::gain, gainLabelR, { "-10", "-5", "0", "5", "10", "15", "20" },
               gainSpan, Colours73::lineLegend, 10.0f, 0, 20);
    drawScale (g, Layout::gain, gainLabelR, { "20", "25", "30", "35", "40", "45", "50", "55", "60", "65", "70", "75", "80" },
               gainSpan, Colours73::engrave, 10.0f, 7, 20);
    engraved (g, "LINE", { 50, 236, 60, 14 }, 11.0f, Justification::centred, Colours73::lineLegend);
    engraved (g, "MIC", { 250, 236, 60, 14 }, 11.0f);
    engraved (g, "GAIN  dB", { 140, 248, 80, 14 }, 9.5f);

    // --- switches ---------------------------------------------------------------------
    engraved (g, "PHASE", Rectangle<float> (70, 14).withCentre (Layout::phase.translated (0, -30)), 9.5f);
    engraved (g, "IMPEDANCE", Rectangle<float> (80, 14).withCentre (Layout::imp.translated (0, -30)), 9.5f);
    engraved (g, "HI", Rectangle<float> (20, 12).withCentre (Layout::imp.translated (24, -12)), 8.5f);
    engraved (g, "LO", Rectangle<float> (20, 12).withCentre (Layout::imp.translated (24, 12)), 8.5f);
    engraved (g, "INV", Rectangle<float> (24, 12).withCentre (Layout::phase.translated (26, -12)), 8.5f);
    engraved (g, "NORM", Rectangle<float> (30, 12).withCentre (Layout::phase.translated (29, 12)), 8.5f);
    engraved (g, "EQ IN", Rectangle<float> (70, 14).withCentre (Layout::eqIn.translated (0, -30)), 9.5f);
    divider (336.0f);

    // --- high shelf -----------------------------------------------------------------
    const StringArray gainLegend { "-", "", "", "", "0", "", "", "", "+" };
    drawScale (g, high, highD * 0.5f + 12.0f, gainLegend, eqGainSpan, Colours73::engrave, 11.0f);
    engraved (g, "HIGH", { 30, high.y - 14, 70, 14 }, 11.0f, Justification::left);
    engraved (g, "12 kHz", { 30, high.y + 1, 70, 14 }, 10.0f, Justification::left);
    engraved (g, "-  dB  +", { 260, high.y - 7, 74, 14 }, 9.5f, Justification::right);

    // --- mid ------------------------------------------------------------------------------
    const float ringLabelR = ringD * 0.5f + 12.0f;
    drawScale (g, mid, ringLabelR, { ".36", ".7", "1.6", "3.2", "4.8", "7.2" }, ringSpan, Colours73::engrave, 10.5f);
    engraved (g, "MID", { 30, mid.y - 14, 70, 14 }, 11.0f, Justification::left);
    engraved (g, "kHz", { 30, mid.y + 1, 70, 14 }, 10.0f, Justification::left);

    // --- low ------------------------------------------------------------------------------
    drawScale (g, low, ringLabelR, { "OFF", "35", "60", "110", "220" }, ringSpan, Colours73::engrave, 10.5f);
    engraved (g, "LOW", { 30, low.y - 14, 70, 14 }, 11.0f, Justification::left);
    engraved (g, "Hz", { 30, low.y + 1, 70, 14 }, 10.0f, Justification::left);
    engraved (g, "-  dB  +", { 260, low.y - 7, 74, 14 }, 9.5f, Justification::right);
    engraved (g, "-  dB  +", { 260, mid.y - 7, 74, 14 }, 9.5f, Justification::right);
    divider (726.0f);

    // --- bottom row -------------------------------------------------------------------
    drawScale (g, Layout::hpf, smallD * 0.5f + 11.0f, { "OFF", "50", "80", "160", "300" }, hpfSpan, Colours73::engrave, 9.0f);
    engraved (g, "HIGH PASS", Rectangle<float> (90, 14).withCentre (Layout::hpf.translated (0, 38)), 9.5f);

    drawScale (g, Layout::trim, smallD * 0.5f + 11.0f, { "-30", "", "", "", "", "", "0", "", "+10" }, trimSpan,
               Colours73::engrave, 9.0f);
    engraved (g, "OUTPUT", Rectangle<float> (90, 14).withCentre (Layout::trim.translated (0, 38)), 9.5f);
}

//==============================================================================
Ruby73Editor::Ruby73Editor (Ruby73Processor& p) : AudioProcessorEditor (p), panel (p)
{
    addAndMakeVisible (panel);
    setResizable (true, true);
    setResizeLimits ((int) (Panel::baseWidth * 0.6), (int) (Panel::baseHeight * 0.6),
                     Panel::baseWidth * 2, Panel::baseHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) Panel::baseWidth / (double) Panel::baseHeight);
    setSize ((int) (Panel::baseWidth * 0.9), (int) (Panel::baseHeight * 0.9));
}

void Ruby73Editor::resized()
{
    const float scale = (float) getWidth() / (float) Panel::baseWidth;
    panel.setTransform (AffineTransform::scale (scale));
}
