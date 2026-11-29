#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

Ruby73Processor::Ruby73Processor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Ruby73", createLayout())
{
    pGain      = apvts.getRawParameterValue (ParamIDs::gain);
    pTrim      = apvts.getRawParameterValue (ParamIDs::trim);
    pHpf       = apvts.getRawParameterValue (ParamIDs::hpf);
    pLowFreq   = apvts.getRawParameterValue (ParamIDs::lowFreq);
    pLowGain   = apvts.getRawParameterValue (ParamIDs::lowGain);
    pMidFreq   = apvts.getRawParameterValue (ParamIDs::midFreq);
    pMidGain   = apvts.getRawParameterValue (ParamIDs::midGain);
    pHighGain  = apvts.getRawParameterValue (ParamIDs::highGain);
    pEqIn      = apvts.getRawParameterValue (ParamIDs::eqIn);
    pPhase     = apvts.getRawParameterValue (ParamIDs::phase);
    pImpedance = apvts.getRawParameterValue (ParamIDs::impedance);
}

AudioProcessorValueTreeState::ParameterLayout Ruby73Processor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray gainChoices;
    for (auto& g : ruby73::kGainSteps)
        gainChoices.add (g.label);

    auto dbAttr = AudioParameterFloatAttributes().withLabel ("dB")
                      .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; });

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::gain, 1 }, "Gain",
                                                        gainChoices, 13 /* MIC 50 = unity */));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::trim, 1 }, "Output Trim",
                                                       NormalisableRange<float> (-30.0f, 10.0f, 0.1f), 0.0f, dbAttr));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::hpf, 1 }, "High Pass",
                                                        StringArray { "OFF", "50 Hz", "80 Hz", "160 Hz", "300 Hz" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::lowFreq, 1 }, "Low Freq",
                                                        StringArray { "OFF", "35 Hz", "60 Hz", "110 Hz", "220 Hz" }, 3));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::lowGain, 1 }, "Low Gain",
                                                       NormalisableRange<float> (-16.0f, 16.0f, 0.1f), 0.0f, dbAttr));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::midFreq, 1 }, "Mid Freq",
                                                        StringArray { "360 Hz", "700 Hz", "1.6 kHz", "3.2 kHz", "4.8 kHz", "7.2 kHz" }, 2));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::midGain, 1 }, "Mid Gain",
                                                       NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f, dbAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::highGain, 1 }, "High 12k Gain",
                                                       NormalisableRange<float> (-16.0f, 16.0f, 0.1f), 0.0f, dbAttr));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::eqIn, 1 }, "EQ In", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::phase, 1 }, "Phase", false));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::impedance, 1 }, "Impedance",
                                                        StringArray { "LO 300", "HI 1200" }, 1));
    return layout;
}

bool Ruby73Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();

    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())
        return false;

    // mono -> mono, stereo -> stereo, and mono -> stereo
    return in == out || (in == AudioChannelSet::mono() && out == AudioChannelSet::stereo());
}

ruby73::Settings Ruby73Processor::readSettings() const
{
    ruby73::Settings s;
    ruby73::decodeGain ((int) pGain->load(), s.gainDb, s.color);
    s.trimDb = pTrim->load();
    s.hpfHz = ruby73::kHpfHz[(size_t) jlimit (0, 4, (int) pHpf->load())];
    s.lowHz = ruby73::kLowHz[(size_t) jlimit (0, 4, (int) pLowFreq->load())];
    s.lowDb = pLowGain->load();
    s.midHz = ruby73::kMidHz[(size_t) jlimit (0, 5, (int) pMidFreq->load())];
    s.midDb = pMidGain->load();
    s.highDb = pHighGain->load();
    s.eqIn = pEqIn->load() > 0.5f;
    s.phaseInvert = pPhase->load() > 0.5f;
    s.impedanceHigh = pImpedance->load() > 0.5f;
    return s;
}

void Ruby73Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    oversampler = std::make_unique<dsp::Oversampling<float>> (
        2, oversamplingOrder, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampler->initProcessing ((size_t) samplesPerBlock);
    setLatencySamples (roundToInt (oversampler->getLatencyInSamples()));

    osRate = sampleRate * (double) (1 << oversamplingOrder);
    for (auto& ch : channels)
        ch.prepare (osRate);

    const auto s = readSettings();
    lastSettings = s;
    coeffs = ruby73::makeCoeffs (s, osRate);
    coeffsValid = true;

    auto initSmooth = [this] (SmoothedValue<double>& sv, double v)
    {
        sv.reset (osRate, 0.03);
        sv.setCurrentAndTargetValue (v);
    };
    initSmooth (gainSmooth, ruby73::dbToGain (s.gainDb));
    initSmooth (driveSmooth, ruby73::kBaseDrive * s.color);
    initSmooth (trimSmooth, ruby73::dbToGain (s.trimDb));
    initSmooth (lowDbSmooth, s.lowDb);
    initSmooth (midDbSmooth, s.midDb);
    initSmooth (highDbSmooth, s.highDb);
}

void Ruby73Processor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    const int numIn = getTotalNumInputChannels();
    const int numOut = jmin (2, getTotalNumOutputChannels());
    const int numSamples = buffer.getNumSamples();

    if (numOut == 0 || numSamples == 0 || oversampler == nullptr)
        return;

    // mono in -> stereo out: feed the same signal to both sides
    if (numIn == 1 && numOut == 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);

    const auto s = readSettings();

    gainSmooth.setTargetValue (ruby73::dbToGain (s.gainDb));
    driveSmooth.setTargetValue (ruby73::kBaseDrive * s.color);
    trimSmooth.setTargetValue (ruby73::dbToGain (s.trimDb));
    lowDbSmooth.setTargetValue (s.lowDb);
    midDbSmooth.setTargetValue (s.midDb);
    highDbSmooth.setTargetValue (s.highDb);

    const bool switchesChanged = ! coeffsValid
        || ! exactlyEqual (s.hpfHz, lastSettings.hpfHz) || ! exactlyEqual (s.lowHz, lastSettings.lowHz)
        || ! exactlyEqual (s.midHz, lastSettings.midHz) || s.impedanceHigh != lastSettings.impedanceHigh;
    lastSettings = s;

    auto eqSettings = s;
    auto refreshCoeffs = [&]
    {
        eqSettings.lowDb = lowDbSmooth.getCurrentValue();
        eqSettings.midDb = midDbSmooth.getCurrentValue();
        eqSettings.highDb = highDbSmooth.getCurrentValue();
        coeffs = ruby73::makeCoeffs (eqSettings, osRate);
        coeffsValid = true;
    };

    if (switchesChanged)
        refreshCoeffs();

    const double polarity = s.phaseInvert ? -1.0 : 1.0;

    dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numOut, (size_t) numSamples);
    auto up = oversampler->processSamplesUp (block);
    const int osSamples = (int) up.getNumSamples();

    float* ch0 = up.getChannelPointer (0);
    float* ch1 = numOut > 1 ? up.getChannelPointer (1) : nullptr;

    constexpr int coeffInterval = 16;
    for (int i = 0; i < osSamples; ++i)
    {
        const bool eqMoving = lowDbSmooth.isSmoothing() || midDbSmooth.isSmoothing() || highDbSmooth.isSmoothing();
        lowDbSmooth.getNextValue(); midDbSmooth.getNextValue(); highDbSmooth.getNextValue();
        if (eqMoving && (i % coeffInterval) == 0)
            refreshCoeffs();

        const double g = gainSmooth.getNextValue() * polarity;
        const double d = driveSmooth.getNextValue();
        const double t = trimSmooth.getNextValue();

        ch0[i] = (float) channels[0].process (ch0[i], coeffs, g, d, t, s.eqIn);
        if (ch1 != nullptr)
            ch1[i] = (float) channels[1].process (ch1[i], coeffs, g, d, t, s.eqIn);
    }

    oversampler->processSamplesDown (block);

    // meter
    const float pkL = buffer.getMagnitude (0, 0, numSamples);
    const float pkR = numOut > 1 ? buffer.getMagnitude (1, 0, numSamples) : pkL;
    meterL.store (jmax (pkL, meterL.load()));
    meterR.store (jmax (pkR, meterR.load()));

    for (int ch = numOut; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);
}

void Ruby73Processor::getStateInformation (MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void Ruby73Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* Ruby73Processor::createEditor()
{
    return new Ruby73Editor (*this);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Ruby73Processor();
}
