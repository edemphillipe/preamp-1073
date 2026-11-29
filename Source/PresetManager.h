#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Factory presets (built in) + user presets saved as files in
//   macOS: ~/Library/Audio/Presets/Edem Audio/Ruby 73/*.r73preset
// Factory presets are also exposed to the host as programs, and the full state
// is saved with the DAW session / host presets (e.g. Logic's preset menu).
class PresetManager
{
public:
    static constexpr const char* extension = ".r73preset";

    struct Factory
    {
        const char* name;
        std::vector<std::pair<const char*, float>> values;  // param ID -> real value (index for choices)
    };

    explicit PresetManager (juce::AudioProcessorValueTreeState&);

    static juce::File getUserFolder();
    static const std::vector<Factory>& getFactoryPresets();

    juce::StringArray getUserPresetNames() const;

    void loadFactory (int index);
    bool loadUser (const juce::String& name);
    bool saveUser (const juce::String& name);
    bool deleteUser (const juce::String& name);

    juce::String getCurrentName() const;
    void setCurrentName (const juce::String&);

    int getCurrentFactoryIndex() const { return currentFactory; }

private:
    void resetToDefaults();

    juce::AudioProcessorValueTreeState& apvts;
    int currentFactory = 0;
};
