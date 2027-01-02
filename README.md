# Gem Reverb Linux
Real-time reverb for system audio (ALSA), with GTK, Qt and terminal (TUI) builds.

## Use
1. `sudo apt install ./gem-reverb-linux_*-gtk.deb` (or `-qt.deb`).
2. Open the app and pick your real speakers or headphones under **Output**.

### Terminal version
`sudo apt install ./gem-reverb-linux_*-tui.deb`, then run `gem-reverb`.
It needs at least an 80x22 terminal. Press `d` to change the output and `q` to quit.
`w` or a click on the **WET** button switches the wet signal on and off.
The other keys are listed at the bottom of the screen. Colours are off if `NO_COLOR` is set.

`gem-osc` (or `gem-oscillator`) shows only the oscilloscope. `1`, `2` and `3` hide or show
DRY, WET and MIX, and the visible traces share the whole screen. If the GTK, Qt or TUI app
is already running the audio, it draws that app's signal; otherwise it runs the audio itself
with the Default preset. Close it before opening another build, as only one can use the audio.
The traces use braille characters on UTF-8 terminals, and block characters on the bare Linux
console, whose usual fonts have no braille. `GEM_BRAILLE=0` or `1` overrides this (for example
`0` inside tmux on the console).

### Sound routing
ALSA only. While the app is running, new playback on the ALSA `default` device goes through the
reverb to your chosen **Output**. It does this with a temporary link, `~/.config/alsa/asoundrc`,
removed when the app closes. After a crash and reboot a leftover link points nowhere and does nothing.
`~/.asoundrc` is never edited. If you already have your own `~/.config/alsa/asoundrc`, the app leaves
it alone and reports that it cannot route. Remove any old Loopback setup from `~/.asoundrc`,
or sound will still go to Loopback when the app is closed.

**Do not use `~/.config/alsa/` for your own ALSA settings.** The app needs `~/.config/alsa/asoundrc`
for its temporary route. Put your own settings in `~/.asoundrc` instead.

Programs choose their device when they open it. After opening or closing the app, restart
playback; some browsers need a full restart.

## Presets
Type a name and press Save. Yours are kept in `~/.config/gem-reverb-linux/presets.txt`.
**Export** writes all of yours to a `.json` file; **Import** adds them back, replacing same names.
Double-click a slider to return it to the loaded preset's value.

## Remembered settings and A/B
Output, preset, sliders and the oscilloscope window are saved on exit to
`~/.config/gem-reverb-linux/settings.txt`. **A/B** flips between two sets of settings and
**Copy to other** makes them equal (TUI: `a` and `c`).

Both features exist in C and C++. `IMPL=c sh build.sh` builds the C ones (default: C for settings, C++ for A/B).
`sh tests/impl.sh` tests both and prints their latency.

## Version numbers
Versions have four parts, `w.x.y.z`:

| Part | Name | Goes up when |
|---|---|---|
| `w` | Main | there is a major new generation of the app |
| `x` | Stable | a new stable release adds features or improvements |
| `y` | Release candidate | a new near-final build is put forward for last checks |
| `z` | Beta | a new test build of upcoming work is shared |

## Build
Push to GitHub and download the packages from the Actions run, or run `sh build.sh`.
