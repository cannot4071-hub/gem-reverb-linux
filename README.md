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
The app never changes `~/.asoundrc`; you manage that file yourself.
This app uses plain ALSA. Put this in `~/.asoundrc`
(several programs can then play at once, all through the reverb):

    pcm.loopmix {
        type dmix
        ipc_key 2048
        slave {
            pcm "hw:Loopback,0,0"
            format S32_LE
            rate 48000
            channels 2
            period_size 1024
            buffer_size 4096
        }
    }

    pcm.boost {
        type softvol
        slave.pcm "loopmix"
        control {
            name "Software Boost"
            card 0
        }
        min_dB -10.0
        max_dB 12.0
        resolution 256
    }

    pcm.!default {
        type plug
        slave.pcm "boost"
    }

    ctl.!default {
        type hw
        card 0
    }

Restart your browser after changing this file.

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
