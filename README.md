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
The traces use braille characters on UTF-8 terminals.

### Sound routing
Run `gem-audio off` once (not with `sudo`). Sound then goes straight to your card while Gem Reverb
is closed, and through the reverb while it is open. Your old `~/.asoundrc` is saved as
`~/.asoundrc.backup`. Restart programs that are playing audio after opening or closing the app.
`gem-audio cards` lists sound cards and `gem-audio card <NAME>` picks the one used while closed.
Several programs can play at once. Bluetooth headphones are not supported.

Closing the app stops the audio path.
If the output reports "busy", another program is holding it.

## Presets
Type a name and press Save. Yours are kept in `~/.config/gem-reverb-linux/presets.txt`.
**Export** writes all of yours to a `.json` file; **Import** adds them back, replacing same names.
Double-click a slider to return it to the loaded preset's value.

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
