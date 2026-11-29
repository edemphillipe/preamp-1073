#include "PluginEditor.h"

using namespace juce;

namespace Layout
{
    // all in base panel coordinates (460 x 940): dark EQ module on the left,
    // silver strip with impedance switch, output fader and VU on the right
    const Rectangle<float> module { 16.0f, 48.0f, 238.0f, 888.0f };
    const Rectangle<float> strip  { 256.0f, 48.0f, 188.0f, 888.0f };
    constexpr float cx = 135.0f;

    const Point<float> gain  { cx, 175.0f };   constexpr float gainD = 112.0f;
    const Point<float> high  { cx, 318.0f };   constexpr float highD = 70.0f;
    const Point<float> mid   { cx, 462.0f };   constexpr float ringD = 104.0f, innerD = 60.0f;
    const Point<float> low   { cx, 612.0f };
    const Point<float> hpf   { cx, 758.0f };   constexpr float hpfD = 84.0f;
    const Point<float> eqIn  { 98.0f, 862.0f };
    const Point<float> phase { 172.0f, 862.0f };

    const Point<float> imp   { 350.0f, 98.0f };
    const Rectangle<float> fader { 318.0f, 170.0f, 64.0f, 560.0f };
    const Rectangle<float> meter { 290.0f, 790.0f, 120.0f, 74.0f };

    constexpr double gainSpan = 300.0, eqGainSpan = 280.0, ringSpan = 240.0, hpfSpan = 200.0;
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
    for (auto* b : { &prev, &next, &save, &del, &size })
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
    size.setTooltip ("Tamanho da janela do plugin");
    size.onClick = [this]
    {
        PopupMenu m;
        const std::pair<const char*, float> sizes[] = { { "Pequeno", 0.55f }, { "Medio", 0.72f }, { "Grande", 0.9f }, { "Muito grande", 1.15f } };
        int id = 1;
        for (auto& [name, scale] : sizes)
            m.addItem (id++, name);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&size), [this, sizes] (int result)
        {
            if (result > 0 && onScaleChosen)
                onScaleChosen (sizes[result - 1].second);
        });
    };

    refreshList();
    startTimerHz (4);
}

void PresetBar::resized()
{
    auto r = getLocalBounds();
    size.setBounds (r.removeFromRight (36));
    r.removeFromRight (3);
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

    setupSlider (gain, "chicken", Layout::gainSpan);
    setupSlider (highGain, "silver", Layout::eqGainSpan);
    setupSlider (midFreq, "cream", Layout::ringSpan);
    setupSlider (midGain, "silver", Layout::eqGainSpan);
    setupSlider (lowFreq, "cream", Layout::ringSpan);
    setupSlider (lowGain, "silver", Layout::eqGainSpan);
    setupSlider (hpf, "navy", Layout::hpfSpan);

    trim.setSliderSnapsToMousePosition (false);
    trim.setPopupDisplayEnabled (true, true, this);
    addAndMakeVisible (trim);

    // stepped switches move one position per small drag
    for (auto* s : { &gain, &midFreq, &lowFreq, &hpf })
        s->setMouseDragSensitivity (180);

    for (juce::Slider* s : { (juce::Slider*) &highGain, (juce::Slider*) &midGain, (juce::Slider*) &lowGain, &trim })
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
    eqIn.getProperties().set ("style", "creamButton");
    phase.getProperties().set ("style", "creamButton");
    impedance.getProperties().set ("style", "toggleH");
    eqIn.setTooltip ("EQ IN: liga/desliga o equalizador");
    phase.setTooltip ("PHASE: inverte a polaridade");
    impedance.setTooltip ("IMPEDANCE: esquerda = LO 300 ohms (mais encorpado), direita = HI 1200 ohms (mais aberto)");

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
    // rendered knobs fill 80% of their square, so the bounds are knob size / 0.8
    auto knob = [] (Point<float> c, float d) { return square (c, d / LookAndFeel73::kKnobFill); };
    gain.setBounds (knob (Layout::gain, gainD));
    highGain.setBounds (knob (high, highD));
    // ring first, inner knob on top so it receives clicks in the middle
    midFreq.setBounds (knob (mid, ringD));
    midGain.setBounds (knob (mid, ringD * 0.58f));
    lowFreq.setBounds (knob (low, ringD));
    lowGain.setBounds (knob (low, ringD * 0.58f));
    hpf.setBounds (knob (Layout::hpf, hpfD));
    trim.setBounds (Layout::fader.getSmallestIntegerContainer());

    eqIn.setBounds (Rectangle<float> (64.0f, 30.0f).withCentre (Layout::eqIn).getSmallestIntegerContainer());
    phase.setBounds (Rectangle<float> (64.0f, 30.0f).withCentre (Layout::phase).getSmallestIntegerContainer());
    impedance.setBounds (Rectangle<float> (60.0f, 26.0f).withCentre (imp).getSmallestIntegerContainer());

    meter.setBounds (Layout::meter.getSmallestIntegerContainer());
    presetBar.setBounds (14, 9, 432, 28);

    midGain.toFront (false);
    lowGain.toFront (false);
}

void Panel::drawDots (Graphics& g, Point<float> c, float radius, int count, double rotaryDegrees, float dotSize)
{
    g.setColour (Colours73::engrave);
    for (int i = 0; i < count; ++i)
    {
        const float t = count > 1 ? (float) i / (float) (count - 1) : 0.5f;
        const float a = degreesToRadians ((float) (-rotaryDegrees * 0.5 + rotaryDegrees * t));
        const auto p = c + Point<float> { std::sin (a), -std::cos (a) } * radius;
        g.fillEllipse (Rectangle<float> (dotSize, dotSize).withCentre (p));
    }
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

        g.setColour (colour);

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

static void drawWood (Graphics& g, Rectangle<float> r)
{
    ColourGradient wg (Colour (0xffc58a4a), r.getX(), 0, Colour (0xff9a6431), r.getRight(), 0, false);
    wg.addColour (0.5, Colour (0xffd59c5c));
    g.setGradientFill (wg);
    g.fillRect (r);
    Random rng (42);
    for (int i = 0; i < 26; ++i)   // grain
    {
        Path p;
        float x = r.getX() + rng.nextFloat() * r.getWidth();
        p.startNewSubPath (x, r.getY());
        for (float y = r.getY(); y < r.getBottom(); y += 40.0f)
        {
            x += (rng.nextFloat() - 0.5f) * 1.6f;
            x = jlimit (r.getX(), r.getRight(), x);
            p.lineTo (x, y + 40.0f);
        }
        g.setColour (Colour (0xff6b3d17).withAlpha (0.12f + rng.nextFloat() * 0.18f));
        g.strokePath (p, PathStrokeType (0.6f + rng.nextFloat() * 1.2f));
    }
    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawRect (r, 1.0f);
}

static void fillTextured (Graphics& g, Rectangle<float> r, Colour top, Colour bottom, const Image& noise, Rectangle<float> all)
{
    ColourGradient grad (top, 0, r.getY(), bottom, 0, r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRect (r);
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (r.toNearestInt());
    g.drawImage (noise, all, RectanglePlacement::stretchToFit);
}

void Panel::paint (Graphics& g)
{
    using namespace Layout;
    auto bounds = getLocalBounds().toFloat();

    if (! texture.isValid())
    {
        texture = Image (Image::ARGB, baseWidth * 2, baseHeight * 2, true);
        Random rng (1073);
        Image::BitmapData px (texture, Image::BitmapData::writeOnly);
        for (int y = 0; y < texture.getHeight(); ++y)
            for (int x = 0; x < texture.getWidth(); ++x)
            {
                const float n = rng.nextFloat();
                px.setPixelColour (x, y, n > 0.5f ? Colours::white.withAlpha ((n - 0.5f) * 0.08f)
                                                  : Colours::black.withAlpha ((0.5f - n) * 0.12f));
            }
    }

    const bool rendered = lnf.getPanelImage().isValid();
    if (rendered)
    {
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.drawImage (lnf.getPanelImage(), bounds, RectanglePlacement::stretchToFit);
    }
    else
    {
    // --- frame: preset header + wooden end cheeks -----------------------------------------------
    g.setColour (Colour (0xff141618));
    g.fillRect (bounds);
    drawWood (g, { 0, 0, 14, bounds.getHeight() });
    drawWood (g, { bounds.getRight() - 14, 0, 14, bounds.getHeight() });
    drawWood (g, { 0, 0, bounds.getWidth(), 6 });
    drawWood (g, { 0, bounds.getBottom() - 4, bounds.getWidth(), 4 });

    // --- dark EQ module --------------------------------------------------------------------------
    fillTextured (g, module, Colour (0xff2d3846), Colour (0xff222b36), texture, bounds);
    g.setColour (Colours::white.withAlpha (0.10f));
    g.drawRect (module.reduced (0.5f), 1.0f);
    for (auto pt : { Point<float> { 34, 66 }, Point<float> { 236, 66 }, Point<float> { 34, 918 }, Point<float> { 236, 918 } })
        LookAndFeel73::drawScrew (g, pt, 6.0f, 0.4f);

    // --- silver strip ---------------------------------------------------------------------------
    auto stripTop = strip.withHeight (98.0f);
    auto stripMid = strip.withTrimmedTop (102.0f).withHeight (620.0f);
    auto stripBot = strip.withTrimmedTop (726.0f);
    for (auto r : { stripTop, stripMid, stripBot })
    {
        fillTextured (g, r, Colour (0xffd9dcde), Colour (0xffb9bdc1), texture, bounds);
        Random rng ((int64) r.getY());
        for (int i = 0; i < 140; ++i)   // brushed
        {
            const float y = r.getY() + rng.nextFloat() * r.getHeight();
            g.setColour ((rng.nextBool() ? Colours::white : Colours::black).withAlpha (0.05f));
            g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        }
        g.setColour (Colours::black.withAlpha (0.45f));
        g.drawRect (r, 1.0f);
        g.setColour (Colours::white.withAlpha (0.6f));
        g.drawLine (r.getX() + 1, r.getY() + 1, r.getRight() - 1, r.getY() + 1, 0.8f);
    }
    for (auto pt : { Point<float> { 350, 182 }, Point<float> { 350, 716 } })
        LookAndFeel73::drawScrew (g, pt, 6.0f, 0.4f);
    }   // vector fallback

    auto dark = [&] (const String& t, Rectangle<float> r, float size, Justification j = Justification::centred)
    {
        g.setFont (FontOptions (size, Font::bold));
        g.setColour (Colours::white.withAlpha (0.5f));
        g.drawText (t, r.translated (0, 0.8f), j);
        g.setColour (Colour (0xff1e2023));
        g.drawText (t, r, j);
    };

    dark ("LO", Rectangle<float> (30, 14).withCentre (imp.translated (-48, 0)), 10.5f);
    dark ("HI", Rectangle<float> (30, 14).withCentre (imp.translated (48, 0)), 10.5f);
    dark ("IMPEDANCE", Rectangle<float> (120, 14).withCentre (imp.translated (0, 22)), 9.5f);
    dark ("RUBY 73", Rectangle<float> (180, 16).withCentre ({ strip.getCentreX(), 140.0f }), 12.0f);

    // fader scale (both sides), position from the trim range -30..+10 dB
    {
        for (float db : { 10.0f, 5.0f, 0.0f, -5.0f, -10.0f, -20.0f, -30.0f })
        {
            const float y = (float) trim.getY() + (float) trim.getPositionOfValue (db);
            const String t = db == 0.0f ? "0" : String ((int) std::abs (db));
            dark (t, { strip.getX() + 6, y - 8, 40, 16 }, 13.0f);
            dark (t, { strip.getRight() - 46, y - 8, 40, 16 }, 13.0f);
            g.setColour (Colour (0xff2a2c2f));
            g.drawLine (strip.getX() + 46, y, strip.getX() + 56, y, 1.0f);
            g.drawLine (strip.getRight() - 56, y, strip.getRight() - 46, y, 1.0f);
        }
    }
    dark ("OUTPUT  dB", Rectangle<float> (120, 14).withCentre ({ strip.getCentreX(), 756.0f }), 10.0f);
    dark ("Ruby 73  v" JucePlugin_VersionString, Rectangle<float> (160, 12).withCentre ({ strip.getCentreX(), 900.0f }), 8.0f);

    // --- module legends ----------------------------------------------------------------------------
    // gain: LINE (amber) and MIC positions, dotted
    const float gainLabelR = gainD * 0.5f + 20.0f;
    drawDots (g, Layout::gain, gainD * 0.5f + 7.0f, 20, gainSpan, 3.0f);
    drawScale (g, Layout::gain, gainLabelR, { "-10", "", "0", "", "+10", "", "+20" },
               gainSpan, Colours73::lineLegend, 10.0f, 0, 20);
    drawScale (g, Layout::gain, gainLabelR, { "20", "", "30", "", "40", "", "50", "", "60", "", "70", "", "80" },
               gainSpan, Colours73::engrave, 10.0f, 7, 20);
    engraved (g, "LINE", Rectangle<float> (40, 12).withCentre (Layout::gain.translated (-68, 72)), 10.0f, Justification::centred, Colours73::lineLegend);
    engraved (g, "MIC", Rectangle<float> (40, 12).withCentre (Layout::gain.translated (68, 72)), 10.0f);
    engraved (g, "dB", Rectangle<float> (40, 12).withCentre (Layout::gain.translated (0, -88)), 10.0f);

    // high shelf
    drawDots (g, high, highD * 0.5f + 7.0f, 11, eqGainSpan, 3.0f);
    engraved (g, "+", Rectangle<float> (16, 14).withCentre (high.translated (-34, -36)), 12.0f);
    engraved (g, "-", Rectangle<float> (16, 14).withCentre (high.translated (34, -36)), 12.0f);
    engraved (g, "0", Rectangle<float> (16, 12).withCentre (high.translated (0, 50)), 9.5f);
    engraved (g, "12k", Rectangle<float> (40, 12).withCentre (high.translated (80, 18)), 9.5f);

    // mid / low concentric
    const float ringLabelR = ringD * 0.5f + 14.0f;
    drawDots (g, mid, ringD * 0.5f + 6.0f, 6, ringSpan, 3.0f);
    drawScale (g, mid, ringLabelR + 4.0f, { ".36", ".7", "1.6", "3.2", "4.8", "7.2" }, ringSpan, Colours73::engrave, 10.0f);
    engraved (g, "kHz", Rectangle<float> (40, 12).withCentre (mid.translated (-82, 40)), 10.0f);
    drawDots (g, low, ringD * 0.5f + 6.0f, 5, ringSpan, 3.0f);
    drawScale (g, low, ringLabelR + 4.0f, { "OFF", "35", "60", "110", "220" }, ringSpan, Colours73::engrave, 10.0f);
    engraved (g, "Hz", Rectangle<float> (40, 12).withCentre (low.translated (-82, 40)), 10.0f);
    for (auto c : { mid, low })
    {
        engraved (g, "+", Rectangle<float> (14, 14).withCentre (c.translated (-80, -48)), 12.0f);
        engraved (g, "-", Rectangle<float> (14, 14).withCentre (c.translated (80, -48)), 12.0f);
    }

    // HPF
    drawDots (g, Layout::hpf, hpfD * 0.5f + 6.0f, 5, hpfSpan, 3.0f);
    drawScale (g, Layout::hpf, hpfD * 0.5f + 18.0f, { "OFF", "50", "80", "160", "300" }, hpfSpan, Colours73::engrave, 10.0f);
    engraved (g, "Hz", Rectangle<float> (40, 12).withCentre (Layout::hpf.translated (-82, 40)), 10.0f);

    // section dividers on the module
    for (float y : { 250.0f, 388.0f, 537.0f, 688.0f, 830.0f })
    {
        g.setColour (Colours::black.withAlpha (0.35f));
        g.drawHorizontalLine ((int) y, module.getX() + 22, module.getRight() - 22);
        g.setColour (Colours::white.withAlpha (0.07f));
        g.drawHorizontalLine ((int) y + 1, module.getX() + 22, module.getRight() - 22);
    }
}

//==============================================================================
Ruby73Editor::Ruby73Editor (Ruby73Processor& p) : AudioProcessorEditor (p), proc (p), panel (p)
{
    addAndMakeVisible (panel);
    setResizable (true, true);
    setResizeLimits ((int) (Panel::baseWidth * minScale), (int) (Panel::baseHeight * minScale),
                     (int) (Panel::baseWidth * maxScale), (int) (Panel::baseHeight * maxScale));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) Panel::baseWidth / (double) Panel::baseHeight);

    // last chosen size is remembered with the plug-in state
    const float saved = (float) (double) proc.apvts.state.getProperty ("uiScale", defaultScale);
    const float scale = jlimit (minScale, maxScale, saved);
    setSize (roundToInt (Panel::baseWidth * scale), roundToInt (Panel::baseHeight * scale));

    panel.getPresetBar().onScaleChosen = [this] (float s)
    {
        setSize (roundToInt (Panel::baseWidth * s), roundToInt (Panel::baseHeight * s));
    };
}

void Ruby73Editor::resized()
{
    const float scale = (float) getWidth() / (float) Panel::baseWidth;
    panel.setTransform (AffineTransform::scale (scale));
    proc.apvts.state.setProperty ("uiScale", scale, nullptr);
}
