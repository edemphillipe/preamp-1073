#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "dsp/Ruby73DSP.h"
#include "PresetManager.h"

namespace ParamIDs
{
    inline constexpr const char* gain      = "gain";
    inline constexpr const char* trim      = "trim";
    inline constexpr const char* hpf       = "hpf";
    inline constexpr const char* lowFreq   = "lowFreq";
    inline constexpr const char* lowGain   = "lowGain";
    inline constexpr const char* midFreq   = "midFreq";
    inline constexpr const char* midGain   = "midGain";
    inline constexpr const char* highGain  = "highGain";
    inline constexpr const char* eqIn      = "eqIn";
    inline constexpr const char* phase     = "phase";
    inline constexpr const char* impedance = "impedance";
}

class Ruby73Processor : public juce::AudioProcessor
{
public:
    Ruby73Processor();
    ~Ruby73Processor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // Factory presets are exposed as host programs
    int getNumPrograms() override { return (int) PresetManager::getFactoryPresets().size(); }
    int getCurrentProgram() override { return presets.getCurrentFactoryIndex(); }
    void setCurrentProgram (int index) override { presets.loadFactory (index); }
    const juce::String getProgramName (int index) override
    {
        const auto& list = PresetManager::getFactoryPresets();
        return juce::isPositiveAndBelow (index, (int) list.size()) ? juce::String (list[(size_t) index].name) : juce::String();
    }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    PresetManager presets { apvts };

    // Output RMS levels for the VU meter (linear, per side; max since last read).
    std::atomic<float> meterL { 0.0f }, meterR { 0.0f };

private:
    ruby73::Settings readSettings() const;

    static constexpr int oversamplingOrder = 2;  // 2^2 = 4x
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    std::array<ruby73::Channel, 2> channels;
    ruby73::SharedCoeffs coeffs;
    ruby73::Settings lastSettings;
    bool coeffsValid = false;
    double osRate = 176400.0;

    juce::SmoothedValue<double> gainSmooth, driveSmooth, trimSmooth;
    juce::SmoothedValue<double> lowDbSmooth, midDbSmooth, highDbSmooth;

    std::atomic<float>* pGain = nullptr; std::atomic<float>* pTrim = nullptr;
    std::atomic<float>* pHpf = nullptr; std::atomic<float>* pLowFreq = nullptr;
    std::atomic<float>* pLowGain = nullptr; std::atomic<float>* pMidFreq = nullptr;
    std::atomic<float>* pMidGain = nullptr; std::atomic<float>* pHighGain = nullptr;
    std::atomic<float>* pEqIn = nullptr; std::atomic<float>* pPhase = nullptr;
    std::atomic<float>* pImpedance = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Ruby73Processor)
};
