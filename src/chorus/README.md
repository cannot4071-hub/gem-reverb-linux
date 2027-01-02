# Gem 60 Chorus DJ-Linux

A plugin for Gem DJ Linux, ported from the C++ chorus in GEM 60 CHORUS.

**The rule: change as little of the original as possible**, so that a newer GEM 60 CHORUS can be dropped in here with its new features. Do not rewrite, restyle, reformat or "improve" the DSP while porting it.

## Files

| File | What it is | When updating from upstream |
|---|---|---|
| `dsp.h` | Upstream `Source/ChorusDSP.h` without JUCE, plus the `Chorus` class that Gem DJ calls | Replace with the new `ChorusDSP.h`, then reapply the changes below |
| `params.h` | Settings, ranges, defaults and value text (from upstream `createLayout()`) | Add new settings at the end |
| `tool.hpp` | The link to the patch, shared by the three front ends | Usually unchanged |
| `gtk.cpp`, `qt.cpp`, `tui.cpp` | Front ends in the Gem style | Add controls for new features only |

Outside this folder, the chorus is connected in `../link.hpp`, `../route.hpp`, `../dj/` and `../../build.sh`.

## What stays out

- JUCE in any form, and plugin formats (VST, AU, standalone wrappers).
- Themes, theme packs, image assets, and the theme and scale menu.
- The NOISE slider, its setting and the noise generator.
- The combined I+II mode. Only I and II are included.

Only the project owner can change this list.

## Updating to a newer GEM 60 CHORUS

1. Compare the new `Source/` folder with the version used for the current port. List the new or changed DSP, settings and controls before editing. Check for new source files too, not only `ChorusDSP.h`.
2. Copy the new `ChorusDSP.h` over `dsp.h`. Keep the `Chorus` class from the bottom of the old `dsp.h`; it is not part of upstream.
3. Remove JUCE as follows. Keep all other code and comments as they are.

| Upstream | Here |
|---|---|
| `#include <juce_...>` | Standard headers and `"params.h"` |
| `juce::jmin`, `jmax`, `jlimit` | The local `jmin`, `jmax`, `jlimit` templates |
| `juce::MathConstants<float>::twoPi` | `kTwoPi` |
| `juce::Decibels::decibelsToGain` | The local `decibelsToGain` |
| `juce::SmoothedValue<..., Linear>` | The local `SmoothedValue` |
| `juce::ScopedNoDenormals` | Nothing: the Gem DJ audio thread already disables denormals |
| `juce::AudioBuffer` | Two `float` arrays, as in `Chorus::process` |
| `AudioProcessorValueTreeState` | `params.h` and `Plugin::ch` in `../link.hpp` |

If upstream uses another JUCE class, write the smallest local equivalent with the same behaviour. A different smoothing type or `juce::dsp` filter needs its own equivalent; do not substitute a similar one.

4. Remove noise: `Params::noise`, `noiseAmp`, `seed`, `noise()`, and the noise argument of `BbdVoice::process`.
5. Remove I+II: `kModeBoth`, its branch in `setParams`, and its entry in `kTrebleCutAmount`. Limit the type to 0..1.
6. Connect new features (next section).

## Adding a setting

1. In `params.h`, add it to the `CH_` enum **just before `CH_N`**, and add its `CHP` row in the same position. Never reorder or remove entries: saved patches store the values by position.
2. In `chorusText`, add its display format. The current fallback prints a speed (`1.0x`).
3. In `Chorus::process` in `dsp.h`, copy it into `bbd60::Params`.
4. Add the control to all three front ends. For GTK and Qt, also add it to `refresh`.
5. **Change `LIVE_MAGIC` in `../link.hpp`** whenever `CH_N` changes, because the shared memory layout changes. Close all Gem apps before running the new build.

For a new mode, also raise the `CH_TYPE` maximum, and update the type conversion in `Chorus::process`, the array size and limit of `kTrebleCutAmount`, and the mode buttons and keys.

## Limits the engine must respect

- Gem DJ runs at 48000 Hz and calls `process` with interleaved stereo, in place, at most 256 frames.
- No memory allocation, locks or file access in `process`.
- When the chorus is switched off in Gem DJ, audio passes through unchanged, including the output level.
- If a newer version adds delay to the dry signal (such as lookahead), tell the owner before including it.

## Look of the apps

Follow `../style/README.txt`: native GTK and Qt widgets with the user's theme, no style sheets or custom colours, and the shared TUI helpers. Use the upstream default theme only to see which controls exist and how they are arranged.

## Before you finish

- Do not change the version unless the owner says so.
- Do not build or run anything without the owner's permission.
- Check that no JUCE reference is left: `grep -rn "juce" src/chorus --include=*.h --include=*.hpp --include=*.cpp`
- With permission, run `sh build.sh`. There are no chorus tests yet, so compare the sound with upstream by ear or by measurement.
- The project compiles with `-ffast-math`, so output may not match upstream sample for sample.
- Tell the owner what you changed, what you left out, and what you did not verify.
