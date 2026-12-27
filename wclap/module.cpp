/*
    NeuralPi as module.wasm: the original's processor, wrapped by the kit's plugin.cpp. NEURALPI_HEADLESS leaves out the editor,
    which is ui.wasm (editor.cpp). The user's files are in the processor's lists and in its state.
*/

#include "PluginProcessor.h"
#include "sync.h"

#include <wclap_juce/plugin.h>

#include <clap/plugin-features.h>

namespace
{
using namespace neural_pi_sync;

/** Runs on the main thread, while the audio thread may be processing. */
struct Page final : wclap_juce::PageExtension
{
    void receive (juce::AudioProcessor& p, std::uint8_t type, const void* payload, std::size_t size) override
    {
        auto& processor = static_cast<NeuralPiAudioProcessor&> (p);

        if (type == kImport)
        {
            pageEditedState = processor.readImport (payload, size);
        }
        else if (type == kRemove && size > 1)
        {
            const auto* bytes = static_cast<const char*> (payload);
            const auto name = juce::String::fromUTF8 (bytes + 1, (int) size - 1);
            if (bytes[0] != 0)
                processor.removeIr (find (processor.irs, name));
            else
                processor.removeModel (find (processor.tones, name));
            pageEditedState = true;
        }
    }

private:
    template <typename List>
    static int find (const List& files, const juce::String& name)
    {
        const auto found = std::find_if (files.begin(), files.end(), [&] (const auto& file) { return file->name == name; });
        return found != files.end() ? (int) (found - files.begin()) : -1;
    }
};
} // namespace

std::unique_ptr<wclap_juce::PageExtension> wclap_juce::createPageExtension() { return std::make_unique<Page>(); }

const wclap_juce::PluginInfo& wclap_juce::getPluginInfo()
{
    static const char* const features[] = { CLAP_PLUGIN_FEATURE_AUDIO_EFFECT, CLAP_PLUGIN_FEATURE_DISTORTION, CLAP_PLUGIN_FEATURE_STEREO,
                                            nullptr };

    static const PluginInfo info {
        "com.GuitarML.NeuralPi", // the original's bundle identifier
        "NeuralPi",
        "GuitarML",
        "https://github.com/GuitarML/NeuralPi",
        JucePlugin_VersionString,
        "Guitar amplifiers and pedals as neural networks, with equaliser, cabinet, delay and reverb",
        features,
        "/ui/index.html",
        345,
        455
    };

    return info;
}
