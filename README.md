# Gem DJ Linux
Real-time audio tools for system sound (ALSA). Each one comes as a GTK, Qt and terminal (TUI) build.

| App | What it does | TUI command |
|---|---|---|
| **Gem DJ Linux** | The main app: ON/OFF, output device, and which tools are in the chain | `gem-dj` |
| **Gem Reverb Linux** | Reverb presets, sliders, A/B and oscilloscope | `gem-reverb`, `gem-osc` |
| **Gem EQ Linux** | 31-band morphing graphic EQ | `gem-eq` |

## Use
1. Install Gem DJ with the tools you want, for example
   `sudo apt install ./gem-dj-linux_*-gtk.deb ./gem-reverb-linux_*-qt.deb ./gem-eq-linux_*-tui.deb`.
2. Open **Gem DJ**, pick your speakers or headphones under **Output** and switch it **ON**.
3. Open the tools. Any toolkit works with any other.

Every tool needs at least one `gem-dj-linux-*` package of the same version. The tools never run audio
themselves: Gem DJ does, and it decides whether reverb and EQ are in the chain. Their settings can be
edited at any time, also when they or Gem DJ are off. Keep Gem DJ open while you listen.
Terminal apps need at least 80x22.

## Route
**Route** in Gem DJ (TUI: `o`) is a patch bay like FL Studio's Patcher. Add as many Reverbs and EQs as you
like (16 in all) and wire Input, through them, to Output. Wires can split and merge; loops are refused.
- A plugin that is off passes its input straight on.
- If no wire leads from Input to Output, you hear nothing. Plugins keep running, so tails ring out.
- A new plugin has no wires. Removing one removes its wires.
- In Reverb and EQ, choose which one you are editing from the list (TUI: `t`).

The first run wires Input, Reverb, EQ, Output. The patch is saved in `~/.config/gem-dj-linux/patch.txt`.

## Gem Reverb
`w` or a click on the **WET** button switches the wet signal on and off.
The other keys are listed at the bottom of the screen. Colours are off if `NO_COLOR` is set.

`gem-osc` (or `gem-oscillator`) shows only the oscilloscope of what Gem DJ is playing. `1`, `2` and `3`
hide or show DRY, WET and MIX. The traces use braille characters on UTF-8 terminals, and block characters
on the bare Linux console. `GEM_BRAILLE=0` or `1` overrides this.

## Gem EQ
Modelled on FL Studio's EQUO.
- Drag on the graph with **Pencil**, **Line** or **Curve**. Right-click returns a band to the preset.
- The box above a band cycles on, locked (cannot be edited), off.
- **VOL / PAN**: level per band, or left/right balance per band.
- Banks **M** and **1-8**: M is always added. **Morph** blends banks 1 to 8; **Interpolate 1-8** fills 2 to 7.
- **Shift** moves the shape up or down in frequency, **Mix** scales it (negative inverts),
  **Smooth** sets how fast changes glide, **Bandwidth** sets how wide each band is.
- **Analyze**: hold while sound plays (TUI: press `n` twice). The current bank gets a curve that
  flattens what was heard.

### Sound routing
ALSA only. While Gem DJ is ON, new playback on the ALSA `default` device goes through
Gem DJ to your chosen **Output**. It does this with a temporary link, `~/.config/alsa/asoundrc`,
removed when Gem DJ is switched off or closed. After a crash and reboot a leftover link points nowhere and does nothing.
`~/.asoundrc` is never edited. If you already have your own `~/.config/alsa/asoundrc`, the app leaves
it alone and reports that it cannot route. Remove any old Loopback setup from `~/.asoundrc`,
or sound will still go to Loopback when Gem DJ is off.

**Do not use `~/.config/alsa/` for your own ALSA settings.** The app needs `~/.config/alsa/asoundrc`
for its temporary route. Put your own settings in `~/.asoundrc` instead.

Programs choose their device when they open it. After opening or closing the app, restart
playback; some browsers need a full restart.

## Presets
Type a name and press Save. Reverb keeps yours in `~/.config/gem-reverb-linux/presets.txt`, EQ in `~/.config/gem-eq-linux/`.
**Export** writes all of yours to a `.json` file; **Import** adds them back, replacing same names.
Double-click a slider to return it to the loaded preset's value.

## Remembered settings and A/B
Each app saves its settings on exit under `~/.config/gem-dj-linux/`, `gem-reverb-linux/`
and `gem-eq-linux/`. **A/B** flips between two sets of settings and
**Copy to other** makes them equal (TUI: `a` and `c`).

Both features exist in C and C++. `IMPL=c sh build.sh` builds the C ones (default: C for settings, C++ for A/B).
`sh tests/impl.sh` tests both and prints their latency.

## Version numbers
All apps always share the one version in `VERSION`.

Versions have four parts, `w.x.y.z`:

| Part | Name | Goes up when |
|---|---|---|
| `w` | Main | there is a major new generation of the app |
| `x` | Stable | a new stable release adds features or improvements |
| `y` | Release candidate | a new near-final build is put forward for last checks |
| `z` | Beta | a new test build of upcoming work is shared |

## Build
Push to GitHub and download the packages from the Actions run, or run `sh build.sh`.
