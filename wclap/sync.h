/*
    What the editor (ui.wasm) and the engine (module.wasm) exchange beside parameters and states. Both hold a complete
    PluginProcessor, but the editor's never plays.

        file        both           the editor's settings (colours and size), ui.xml in the original's folder, see
                                   wclap_juce/file_sync.h. To the module when the user has changed them, back when a page opens
        ready       module -> UI   empty, when a page opens, after the file
        gain        module -> UI   Gain, about 30 times a second while the module gets to run

    What it has learned is in the state. Everything here runs on the main thread.
*/

#pragma once

#include "PluginProcessor.h"

#include <wclap_juce/file_sync.h>
#include <wclap_juce/protocol.h>

#include <cstring>

namespace zl_sync
{
enum Frame : uint8_t
{
    kFile = juce::webclap::protocol::firstPluginType,
    kReady,
    kGain
};

struct Gain
{
    float gain;           // in dB, the large number
    uint32_t numBlocks;   // of audio so far: the gain is an old one as long as they stay the same
    uint32_t isUpToDate;  // 1 if it is right although there is no audio
};

/** False if the frame is damaged. */
template <typename T>
bool read (const void* data, size_t size, T& value)
{
    static_assert (std::is_trivially_copyable_v<T>);
    if (size != sizeof (T))
        return false;
    std::memcpy (&value, data, sizeof (T));
    return true;
}

/** The original's, see State/property.h. */
inline juce::File getSettingsFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Audio").getChildFile ("Presets").getChildFile (JucePlugin_Manufacturer).getChildFile (JucePlugin_Name);
}
} // namespace zl_sync
