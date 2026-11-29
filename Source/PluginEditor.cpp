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
    const Rectangle<float> meter { 146.0f, 742.0f, 68.0f, 30.0f };

    constexpr double gainSpan = 300.0, eqGainSpan = 280.0, ringSpan = 240.0, hpfSpan = 240.0, trimSpan = 280.0;
}

static Rectangle<int> square (Point<float> c, float d)
{
    return Rectangle<float> (d, d).withCentre (c).getSmallestIntegerContainer();
}

//==============================================================================
void LevelMeter::timerCallback()
{
    auto decay = [] (float current, float incoming)
    {
        const float db = Decibels::gainToDecibels (incoming, -60.0f);
        return jmax (db, current - 1.5f);
    };
    levelL = decay (levelL, proc.meterL.exchange (0.0f));
    levelR = decay (levelR, proc.meterR.exchange (0.0f));
    repaint();
}

void LevelMeter::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xff1d2024));
    g.fillRoundedRectangle (r, 3.0f);

    constexpr int leds = 10;
    const float thresholds[leds] = { -40, -30, -24, -18, -12, -9, -6, -3, -1, 0 };
    auto rows = r.reduced (4.0f);
    const float rowH = rows.getHeight() / 2.0f;

    for (int side = 0; side < 2; ++side)
    {
        const float level = side == 0 ? levelL : levelR;
        auto row = rows.removeFromTop (rowH).reduced (0.0f, 2.0f);
        const float w = row.getWidth() / (float) leds;
        for (int i = 0; i < leds; ++i)
        {
            const Colour c = i >= 9 ? Colours73::lampRed : (i >= 7 ? Colours73::lampAmber : Colour (0xff4fd06a));
            const bool lit = level >= thresholds[i];
            g.setColour (lit ? c : c.darker (2.6f).withSaturation (0.35f));
            g.fillRoundedRectangle (row.getX() + w * (float) i + 0.8f, row.getY(), w - 1.6f, row.getHeight(), 1.0f);
        }
    }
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
    eqIn.getProperties().set ("style", "lampRed");
    phase.getProperties().set ("style", "lampAmber");
    impedance.getProperties().set ("style", "lampAmber");
    eqIn.setTooltip ("EQ IN: liga/desliga o equalizador");
    phase.setTooltip ("PHASE: inverte a polaridade");
    impedance.setTooltip ("IMPEDANCE: apagado = LO 300 ohms (mais encorpado), aceso = HI 1200 ohms (mais aberto)");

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

    auto btn = [] (Point<float> c) { return Rectangle<float> (44.0f, 30.0f).withCentre (c).getSmallestIntegerContainer(); };
    phase.setBounds (btn (Layout::phase));
    impedance.setBounds (btn (Layout::imp));
    eqIn.setBounds (btn (Layout::eqIn));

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

    // --- module front ------------------------------------------------------------
    g.setColour (Colour (0xff1a1c1f));
    g.fillRect (bounds);
    auto face = bounds.reduced (3.0f);
    ColourGradient grad (Colours73::panelTop, 0, face.getY(), Colours73::panelBottom, 0, face.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (face, 4.0f);

    // fine brushed texture
    Random rng (73);
    for (int i = 0; i < 260; ++i)
    {
        const float y = face.getY() + rng.nextFloat() * face.getHeight();
        g.setColour ((rng.nextBool() ? Colours::white : Colours::black).withAlpha (0.025f));
        g.drawHorizontalLine ((int) y, face.getX(), face.getRight());
    }

    for (auto pt : { Point<float> { 20, 20 }, Point<float> { 340, 20 }, Point<float> { 20, 800 }, Point<float> { 340, 800 } })
        LookAndFeel73::drawScrew (g, pt, 7.0f, 0.6f);

    // --- header -------------------------------------------------------------------
    engraved (g, "RUBY 73", { 0, 14, 360, 30 }, 26.0f);
    engraved (g, "CLASS A  MIC PRE  /  EQ", { 0, 44, 360, 16 }, 10.5f);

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
    engraved (g, "PHASE", Rectangle<float> (70, 14).withCentre (Layout::phase.translated (0, -26)), 9.5f);
    engraved (g, "IMP  LO/HI", Rectangle<float> (80, 14).withCentre (Layout::imp.translated (0, -26)), 9.5f);
    engraved (g, "EQ IN", Rectangle<float> (70, 14).withCentre (Layout::eqIn.translated (0, -26)), 9.5f);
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
    engraved (g, "LEVEL", Rectangle<float> (90, 14).withCentre (meter.getBounds().toFloat().getCentre().translated (0, 30)), 9.5f);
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
