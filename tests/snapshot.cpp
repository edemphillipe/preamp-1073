// Renders the plugin editor to a PNG file: Ruby73Snapshot out.png [scale]
#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

extern juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "snapshot.png"));
    const float scale = argc > 2 ? (float) std::atof (argv[2]) : 2.0f;

    auto processor = std::unique_ptr<juce::AudioProcessor> (createPluginFilter());
    processor->setPlayConfigDetails (2, 2, 48000.0, 512);
    processor->prepareToPlay (48000.0, 512);

    // a few non-default settings so the knobs show some movement
    if (argc > 3)
    {
        auto set = [&] (const char* id, float norm) { for (auto* p : processor->getParameters()) if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p)) if (rp->getParameterID() == id) rp->setValueNotifyingHost (norm); };
        set ("gain", 0.8f); set ("highGain", 0.7f); set ("midGain", 0.35f); set ("midFreq", 0.6f);
        set ("lowGain", 0.75f); set ("hpf", 0.25f); set ("phase", 1.0f);
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor->createEditor());
    editor->setSize ((int) (360 * 1.0f), (int) (820 * 1.0f));

    auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, scale);
    juce::FileOutputStream stream (out);
    stream.setPosition (0); stream.truncate();
    juce::PNGImageFormat().writeImageToStream (image, stream);
    std::printf ("wrote %s (%dx%d)\n", out.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
    editor.reset();
    return 0;
}
