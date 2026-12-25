/*
    ZL Loudness Match as module.wasm: the original's processor, wrapped by the kit's plugin.cpp. ZLLMATCH_HEADLESS leaves out
    the editor, which is ui.wasm (editor.cpp). sync.h lists what the two exchange beside parameters and states.
*/

#include "sync.h"

#include <wclap_juce/plugin.h>

#include <clap/plugin-features.h>

#include <atomic>

namespace
{
using namespace zl_sync;

/** Runs on the main thread, while the audio thread may be processing. */
struct Page final : wclap_juce::PageExtension
{
    void receive (juce::AudioProcessor&, std::uint8_t type, const void* payload, std::size_t size) override
    {
        if (type == kFile)
            files.receive (payload, size);
    }

    void opened() override
    {
        files.forget();
        justOpened = true;
    }

    void update (juce::AudioProcessor& processor, const Sender& send) override
    {
        if (justOpened)
        {
            if (! files.sendChanges ([&] (const auto& frame) { send (kFile, frame.data(), frame.size()); }, 1 << 20))
                return;
            send (kReady, nullptr, 0);
            justOpened = false;
        }

        const Gain gain { static_cast<PluginProcessor&> (processor).getController()->getGain(), numBlocks.load(), isUpToDate ? 1u : 0u };
        send (kGain, &gain, sizeof (gain));
    }

    bool needsMainThread (juce::AudioProcessor&) const noexcept override
    {
        ++numBlocks;
        return false;
    }

    /** processBlock looks up the gain. While the host doesn't process, nobody would. */
    void runMainThread (juce::AudioProcessor& processor) override
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (const auto blocks = numBlocks.load(); blocks != lastBlocks || lastBlockTime == 0)
        {
            lastBlocks = blocks;
            lastBlockTime = juce::jmax (1u, now);
        }

        isUpToDate = now - lastBlockTime >= 300;
        if (isUpToDate && processor.getSampleRate() > 0.0) // not before the host has activated it
            static_cast<PluginProcessor&> (processor).getController()->updateGainWithoutAudio();
    }

private:
    wclap_juce::FileSync files { getSettingsFolder() };
    mutable std::atomic<uint32_t> numBlocks { 0 }; // counted by the audio thread
    uint32_t lastBlocks = 0;
    juce::uint32 lastBlockTime = 0;
    bool justOpened = false, isUpToDate = false;
};
} // namespace

std::unique_ptr<wclap_juce::PageExtension> wclap_juce::createPageExtension() { return std::make_unique<Page>(); }

const wclap_juce::PluginInfo& wclap_juce::getPluginInfo()
{
    static const char* const features[] = { CLAP_PLUGIN_FEATURE_AUDIO_EFFECT, CLAP_PLUGIN_FEATURE_ANALYZER, CLAP_PLUGIN_FEATURE_UTILITY, nullptr };

    static const PluginInfo info {
        "com.ZL.ZLLMatch", // the original's bundle id, it has no CLAP
        JucePlugin_Name,
        JucePlugin_Manufacturer,
        "https://github.com/ZL-Audio/ZLLMatch",
        JucePlugin_VersionString,
        "Matches the loudness of its input to a target or to its sidechain",
        features,
        "/ui/index.html",
        (std::uint32_t) zlstate::windowW::defaultV,
        (std::uint32_t) zlstate::windowH::defaultV
    };

    return info;
}
