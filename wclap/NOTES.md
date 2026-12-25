# ZL Loudness Match

A WCLAP port of [ZL Loudness Match](https://github.com/ZL-Audio/ZLLMatch) (ZLLMatch) by zsliu98, release v0.2.4. It is not an official
build.

Build: `scripts/build-port.sh ../zl-loudness-match` in `circuit-forge`. No submodules are needed.

## How to use it

Choose "Learn", play, choose "Effect": the large number is the gain it has found. With "Side" on "Value" it goes to the target, on
"Aux" to the loudness of the second input. In "Effect" it also writes the gain into its parameter "Gain (dB)", which "Envelope" plays back.

## What works

`check-port.sh` passes. Tried by script in the kit's test page, in Chromium, WebKit and Firefox:

- learning and matching to the target and to the sidechain, the four menus, the four dials, the switch
- what it has learned after reopening the editor, after saving and loading, and while the host has stopped the audio
- the envelope, automation by the host, the colours (double click on the logo) and the size, also after reopening
- a connected, a silent and a missing sidechain

The editor was compared with pictures of the unchanged v0.2.4, drawn natively with its own JUCE 7.0.8, and with `docs/screenshot.png`. All
parts are there; the text is a little lighter.

The sound of the unchanged original with its JUCE and of these sources with the kit's JUCE is identical to the bit in 60 scenes, and that
of the finished `module.wasm` in 48.

## What doesn't

- "Period: Segment" needs a host that tells the song position. "Learn" measures only while the host plays, as in the original; a
  host without any transport counts as playing.
- The original keeps colours and size in a file for all its instances, not in the state. Here they are kept as long as the plugin is
  loaded, and beyond that only if the host gives the plugin a folder.

As in the original:

- A silent or missing sidechain counts as very quiet: with "Aux" the gain goes down to the bound, -30 dB at first.
- **Loud**: with "Value", learning from silence, or while the host is stopped, sets the gain to the bound, +30 dB at first. The next sound
  is then played 30 dB louder.
- A new instance that loads a state with "Effect" plays with the right gain, but its parameter "Gain (dB)" stays at the saved value and
  doesn't follow later changes until the mode is changed. A host that records it for "Envelope" gets that old value.
- Before the position where learning started, and after the last learned segment, the gain is 0 dB.
- Loading a state with "Effect" while the plugin is in "Learn" learns once more, over what the state has brought. Loading it again,
  now in "Effect", brings it back. A new instance isn't concerned.
- RMS-G compares the power of a block with the gate's amplitude, so its gate is at half of the shown value: -60 dB works like -30.
- Learning allocates memory on the audio thread.

Not tested: the page in a native host, long sessions, touch.

## What was changed

- `PluginProcessor.cpp`: no editor with `ZLLMATCH_HEADLESS`. `module.wasm` plays and has no editor, `ui.wasm` holds a second processor
  that is only edited and shown.
- `Controller.h`: without a transport from the host it read a position that wasn't there, or crashed. It crashed, too, when the mode was
  changed or a state saved or loaded while audio ran: two threads changed the same lists. Now they share a lock, for which the audio thread
  never waits. `updateGainWithoutAudio()` finds the gain for the editor of a host that has stopped the audio.
  `ZLLMATCH_EDITOR_ONLY` keeps the page's processor from writing the gain parameter.
- `Matcher.h`, `dsp_defines.h`: a state without learned values, or with a damaged size, is taken as empty.
- `main_panel.h`: an editor opened in "Learn" or "Envelope" dims the right controls. It always showed those of "Effect".
- `combobox_look_and_feel.h`: menus open below their box, as they did with JUCE 7. JUCE 8 lays them over it.
- `state_definitions.h`: without an include that it doesn't use.

## Licences

- The release has the MIT licence, but 16 of its files say GPL-3.0-or-later in their headers, so the whole is under the GPL. The author
  changed the repository's licence to the GPL in February 2024. Both texts are in the bundle.
- LUFSMeter by Klangfreund is MIT, see `source/DSP/LUFSMeter/README.rst`.
- Open Sans SemiBold is Apache-2.0, from the font's own name table.
- The two logos are the author's own drawings. The README names no exception for them.
