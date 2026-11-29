#include "PresetManager.h"

using namespace juce;

static const Identifier presetNameId { "presetName" };

PresetManager::PresetManager (AudioProcessorValueTreeState& s) : apvts (s)
{
    if (! apvts.state.hasProperty (presetNameId))
        apvts.state.setProperty (presetNameId, getFactoryPresets().front().name, nullptr);
}

File PresetManager::getUserFolder()
{
   #if JUCE_MAC
    auto base = File::getSpecialLocation (File::userHomeDirectory).getChildFile ("Library/Audio/Presets");
   #else
    auto base = File::getSpecialLocation (File::userApplicationDataDirectory);
   #endif
    return base.getChildFile ("Edem Audio").getChildFile ("Ruby 73");
}

// Gain indices: 0..6 = LINE -10..+20, 7..19 = MIC 20..80 (13 = MIC 50 = unity)
const std::vector<PresetManager::Factory>& PresetManager::getFactoryPresets()
{
    static const std::vector<Factory> presets {
        { "Default (flat, unity)", {} },
        { "Guitar DI - Warm Clean",
          { { "gain", 15 }, { "trim", -10 }, { "hpf", 1 }, { "lowFreq", 3 }, { "lowGain", 2.5f },
            { "midFreq", 2 }, { "midGain", 1.5f }, { "highGain", 2.0f } } },
        { "Guitar Amp - Crunch Push",
          { { "gain", 17 }, { "trim", -19 }, { "hpf", 2 }, { "lowFreq", 3 }, { "lowGain", -2.0f },
            { "midFreq", 3 }, { "midGain", 3.5f }, { "highGain", 1.0f } } },
        { "Guitar Amp - Mic'd Cab Thicken",
          { { "gain", 15 }, { "trim", -10 }, { "hpf", 2 }, { "lowFreq", 2 }, { "lowGain", 3.0f },
            { "midFreq", 4 }, { "midGain", -2.0f }, { "highGain", 2.5f } } },
        { "Guitar Lead - Presence",
          { { "gain", 16 }, { "trim", -14 }, { "hpf", 2 }, { "lowFreq", 3 }, { "lowGain", -1.5f },
            { "midFreq", 2 }, { "midGain", 4.0f }, { "highGain", 1.5f } } },
        { "Guitar Stereo Bus - Glue",
          { { "gain", 14 }, { "trim", -5 }, { "hpf", 1 }, { "lowFreq", 3 }, { "lowGain", 1.5f },
            { "midFreq", 3 }, { "midGain", 1.0f }, { "highGain", 2.0f } } },
        { "Acoustic Guitar - Sparkle",
          { { "gain", 13 }, { "trim", 0 }, { "hpf", 2 }, { "lowFreq", 4 }, { "lowGain", -2.5f },
            { "midFreq", 1 }, { "midGain", -1.5f }, { "highGain", 4.5f } } },
        { "Bass - Body and Growl",
          { { "gain", 16 }, { "trim", -15 }, { "hpf", 0 }, { "lowFreq", 2 }, { "lowGain", 4.0f },
            { "midFreq", 1 }, { "midGain", 2.5f }, { "highGain", -1.0f } } },
        { "Vocal - Air and Warmth",
          { { "gain", 14 }, { "trim", -5 }, { "hpf", 2 }, { "lowFreq", 3 }, { "lowGain", 1.0f },
            { "midFreq", 3 }, { "midGain", 1.5f }, { "highGain", 3.5f } } },
        { "Hot Saturation - MIC 80",
          { { "gain", 19 }, { "trim", -26 }, { "hpf", 1 }, { "lowFreq", 3 }, { "lowGain", 0.0f },
            { "midFreq", 2 }, { "midGain", 0.0f }, { "highGain", 0.0f } } },
    };
    return presets;
}

void PresetManager::resetToDefaults()
{
    for (auto* p : apvts.processor.getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->getDefaultValue());
}

void PresetManager::loadFactory (int index)
{
    const auto& list = getFactoryPresets();
    index = jlimit (0, (int) list.size() - 1, index);
    resetToDefaults();
    for (auto& [id, value] : list[(size_t) index].values)
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    currentFactory = index;
    setCurrentName (list[(size_t) index].name);
}

StringArray PresetManager::getUserPresetNames() const
{
    StringArray names;
    for (auto& f : getUserFolder().findChildFiles (File::findFiles, false, String ("*") + extension))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

bool PresetManager::saveUser (const String& rawName)
{
    const auto name = File::createLegalFileName (rawName.trim());
    if (name.isEmpty())
        return false;

    auto folder = getUserFolder();
    if (! folder.createDirectory())
        return false;

    setCurrentName (name);
    auto state = apvts.copyState();
    auto xml = state.createXml();
    return xml != nullptr && xml->writeTo (folder.getChildFile (name + extension));
}

bool PresetManager::loadUser (const String& name)
{
    auto file = getUserFolder().getChildFile (name + extension);
    auto xml = XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;

    apvts.replaceState (ValueTree::fromXml (*xml));
    setCurrentName (name);
    return true;
}

bool PresetManager::deleteUser (const String& name)
{
    auto file = getUserFolder().getChildFile (name + extension);
    return file.existsAsFile() && file.deleteFile();
}

String PresetManager::getCurrentName() const
{
    return apvts.state.getProperty (presetNameId).toString();
}

void PresetManager::setCurrentName (const String& name)
{
    apvts.state.setProperty (presetNameId, name, nullptr);
}
