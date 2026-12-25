/*
    ZL Loudness Match's editor as ui.wasm.

    The original editor runs on the original's processor, which never processes audio here. The kit's bridge carries the
    parameters and states. The rest is the glue in this file, see sync.h: the editor's settings and the gain.

    The original keeps colours and size in a file, which its editor reads when it is constructed. So it is created once the
    module has sent it.

    The exports at the end are called from webclap-ui.js.
*/

#include <emscripten.h>

#include <wclap_juce/editor.h>
#include <wclap_juce/editor_bridge.h>

#include "BinaryData.h"
#include "PluginEditor.h"
#include "sync.h"

#include <optional>

EM_JS (void, wclap_js_send, (const void* data, int size), {
    const host = Module["webclapHost"];
    if (host && host.send) host.send (HEAPU8.slice (data, data + size));
});

namespace
{
using namespace zl_sync;

using Settings = std::array<float, 3>;

struct App
{
    std::unique_ptr<juce::ScopedJuceInitialiser_GUI> juce;
    std::unique_ptr<PluginProcessor> processor;
    std::unique_ptr<juce::webclap::ProcessorBridge> bridge;
    std::unique_ptr<juce::AudioProcessorEditor> editor;

    wclap_juce::FileSync files { getSettingsFolder() };
    Settings settings {};                                // what the module has
    bool settingsReceived = false, userChangedSettings = false;

    std::array<float, 9> values {};                      // of the parameters the gain depends on
    bool needsGain = false;                              // the one shown may be from before the last change
    std::optional<uint32_t> numBlocks;                   // of the first gain after it
    double askTime = 0.0;
    bool stateLoaded = false;                            // by the host
    int snapshotsReceived = 0;

    int lastWidth = 0, lastHeight = 0;
    double pixelRatio = 1.0, startTime = -1.0;
};

App* app = nullptr;

void sendToHost (const void* data, size_t size) { wclap_js_send (data, (int) size); }

Settings getSettings()
{
    const auto value = [] (const char* id) { return app->processor->states.getRawParameterValue (id)->load(); };
    return { value (zlstate::uiStyle::ID), value (zlstate::windowW::ID), value (zlstate::windowH::ID) };
}

void createEditor()
{
    app->editor.reset (app->processor->createEditorIfNeeded()); // reads the file
    app->editor->setTopLeftPosition (0, 0);
    app->settings = getSettings();
    app->lastWidth = app->editor->getWidth();
    app->lastHeight = app->editor->getHeight();
    juce::webclap::setDesktop (app->lastWidth, app->lastHeight, app->pixelRatio);

    app->editor->addToDesktop (0);
    app->editor->setVisible (true);
    app->bridge->sendResize (app->lastWidth, app->lastHeight);
}

void followSize()
{
    const auto width = app->editor->getWidth(), height = app->editor->getHeight();

    if (width != app->lastWidth || height != app->lastHeight)
    {
        app->lastWidth = width;
        app->lastHeight = height;
        app->bridge->sendResize (width, height);
    }
}

/** The editor writes the file later in its own time, often several times within a second and with the same length, which
    FileSync can't tell apart. So it is written here, once the mouse is up, and always sent. */
void sendSettings()
{
    if (const auto now = getSettings(); now != app->settings && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
    {
        app->settings = now;
        app->userChangedSettings = true;
        zlstate::Property().saveAPVTS (app->processor->states);
        app->files.forget();
        app->files.sendChanges ([] (const auto& frame) { app->bridge->sendPluginFrame (kFile, frame.data(), frame.size()); }, 1 << 20);
    }
}

//==============================================================================
void expectGain (double timeMs)
{
    app->needsGain = true;
    app->numBlocks.reset();
    app->askTime = timeMs + 400.0;
}

void showGain (const Gain& gain)
{
    app->processor->getController()->setGain (gain.gain);

    if (gain.isUpToDate != 0 || (app->numBlocks.has_value() && gain.numBlocks != *app->numBlocks))
        app->needsGain = false;
    app->numBlocks = gain.numBlocks;
}

/** The module sends the gain while the host runs audio. A host that has stopped it lets the module run only after a page's
    hello, so that is what it gets. */
void askForGain (double timeMs)
{
    const auto value = [] (const char* id) { return app->processor->parameters.getRawParameterValue (id)->load(); };
    const std::array values { value (zldsp::strength::ID), value (zldsp::gate::ID), value (zldsp::target::ID), value (zldsp::bound::ID),
        value (zldsp::ceil::ID), value (zldsp::mode::ID), value (zldsp::period::ID), value (zldsp::loudness::ID), value (zldsp::side::ID) };

    if (std::exchange (app->values, values) != values || (app->stateLoaded && app->snapshotsReceived == app->bridge->getSnapshotsReceived()))
        expectGain (timeMs);
    app->stateLoaded = false;
    app->snapshotsReceived = app->bridge->getSnapshotsReceived(); // those come with an answer

    if (app->needsGain && timeMs >= app->askTime && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
    {
        app->askTime = timeMs + 400.0;
        app->bridge->sendHello();
    }
}

void receiveFrame (juce::uint8 type, const juce::uint8* payload, size_t size)
{
    if (type == kFile)
    {
        if (! app->userChangedSettings)
            app->files.receive (payload, size);
    }
    else if (type == kReady)
    {
        // It may come late, when the host starts the module
        if (! std::exchange (app->settingsReceived, true) && app->editor != nullptr && ! app->userChangedSettings)
        {
            app->processor->editorBeingDeleted (app->editor.get()); // as a plugin wrapper does
            app->editor.reset();
            createEditor();
        }
    }
    else if (Gain gain {}; type == kGain && read (payload, size, gain))
    {
        showGain (gain);
    }
}
} // namespace

extern "C"
{
EMSCRIPTEN_KEEPALIVE void wclap_ui_set_screen (int width, int height)
{
    juce::webclap::setScreenSize (width, height);
}

EMSCRIPTEN_KEEPALIVE int wclap_ui_init (double pixelRatio)
{
    if (app != nullptr)
        return 1;

    app = new App();
    app->pixelRatio = pixelRatio;

    juce::webclap::registerFont (BinaryData::OpenSansSemiBold_ttf, (size_t) BinaryData::OpenSansSemiBold_ttfSize, true);
    juce::webclap::setDesktop (16, 16, pixelRatio);

    app->juce = std::make_unique<juce::ScopedJuceInitialiser_GUI>();
    app->processor = std::make_unique<PluginProcessor>();
    app->bridge = std::make_unique<juce::webclap::ProcessorBridge> (*app->processor, sendToHost);
    app->bridge->onPluginFrame = receiveFrame;
    app->bridge->onRemoteState = [] { app->stateLoaded = true; };
    app->bridge->sendHello();
    return 1;
}

/** Returns the number of dirty rectangles to copy to the canvas. */
EMSCRIPTEN_KEEPALIVE int wclap_ui_frame (double timeMs)
{
    if (app == nullptr)
        return 0;

    if (app->startTime < 0)
        app->startTime = timeMs;

    // Without an answer from the module after a second, it shows the defaults
    if (app->editor == nullptr
        && ((app->settingsReceived && app->bridge->getSnapshotsReceived() > 0) || timeMs - app->startTime > 1000.0))
        createEditor();

    const auto changed = juce::webclap::tick (timeMs);

    if (app->editor != nullptr)
    {
        followSize();
        sendSettings();
        askForGain (timeMs);
    }

    app->bridge->flush();

    return changed ? (int) juce::webclap::getDirtyRects().size() : 0;
}

EMSCRIPTEN_KEEPALIVE void wclap_ui_set_desktop (int width, int height, double pixelRatio)
{
    if (app != nullptr)
        app->pixelRatio = pixelRatio;

    juce::webclap::setDesktop (width, height, pixelRatio);
}

EMSCRIPTEN_KEEPALIVE const uint8_t* wclap_ui_framebuffer() { return juce::webclap::getFramebuffer(); }
EMSCRIPTEN_KEEPALIVE int wclap_ui_framebuffer_width()      { return juce::webclap::getFramebufferWidth(); }
EMSCRIPTEN_KEEPALIVE int wclap_ui_framebuffer_height()     { return juce::webclap::getFramebufferHeight(); }

/** x, y, width, height per rectangle, physical pixels. */
EMSCRIPTEN_KEEPALIVE const int* wclap_ui_dirty_rects()
{
    return reinterpret_cast<const int*> (juce::webclap::getDirtyRects().data());
}

EMSCRIPTEN_KEEPALIVE void wclap_ui_mouse (int type, float x, float y, int buttons, int modifiers)
{
    juce::webclap::mouse ((juce::webclap::MouseEventType) type, x, y, buttons, modifiers);
}

EMSCRIPTEN_KEEPALIVE int wclap_ui_wheel (float x, float y, float deltaX, float deltaY, int isSmooth, int modifiers)
{
    return juce::webclap::wheel (x, y, deltaX, deltaY, isSmooth != 0, modifiers) ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE int wclap_ui_key (int isDown, int keyCode, int textCharacter, int modifiers)
{
    return juce::webclap::key (isDown != 0, keyCode, (juce::juce_wchar) textCharacter, modifiers) ? 1 : 0;
}

EMSCRIPTEN_KEEPALIVE void wclap_ui_focus (int hasFocus) { juce::webclap::focus (hasFocus != 0); }

EMSCRIPTEN_KEEPALIVE void wclap_ui_clipboard (const char* utf8)
{
    juce::webclap::setClipboardText (juce::String::fromUTF8 (utf8));
}

/** A protocol frame from the DSP side (relayed by the host). */
EMSCRIPTEN_KEEPALIVE void wclap_ui_receive (const uint8_t* data, int size)
{
    if (app != nullptr)
        app->bridge->receive (data, (size_t) size);
}

/** Parameter list as JSON, for test hosts that have no DSP module to ask. Not part of the protocol. */
EMSCRIPTEN_KEEPALIVE const char* wclap_ui_describe()
{
    static std::string json;

    if (app == nullptr)
        return "[]";

    juce::Array<juce::var> list;

    for (auto* parameter : app->processor->getParameters())
    {
        auto* object = new juce::DynamicObject();
        object->setProperty ("id", (juce::int64) juce::webclap::ProcessorBridge::clapIdFor (*parameter));
        object->setProperty ("name", parameter->getName (64));
        object->setProperty ("value", parameter->getValue());
        object->setProperty ("text", parameter->getCurrentValueAsText());
        list.add (juce::var (object));
    }

    json = juce::JSON::toString (juce::var (list), true).toStdString();
    return json.c_str();
}

/** Display text for a normalised value, for the same test hosts. */
EMSCRIPTEN_KEEPALIVE const char* wclap_ui_value_text (uint32_t clapId, double value)
{
    static std::string text;

    if (app == nullptr)
        return "";

    if (auto* parameter = app->bridge->findParameter (clapId))
        text = parameter->getText ((float) value, 32).toStdString();
    else
        text.clear();

    return text.c_str();
}
}
