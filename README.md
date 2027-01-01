# Gem Reverb Linux
Real-time reverb for system audio (ALSA), with GTK and Qt builds.

## Use
1. `sudo apt install ./gem-reverb-linux_*-gtk.deb` (or `-qt.deb`).
2. In your sound settings, send audio **to the "Loopback" device** (device 0).
3. Open the app and pick your real speakers or headphones under **Output**.

Without PulseAudio or PipeWire, skip step 2 and put this in `~/.asoundrc`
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

Closing the app stops the audio path, so switch your output back to the speakers.
If the output reports "busy", another program or the sound server is holding it.

## Build
Push to GitHub and download the packages from the Actions run, or run `sh build.sh`.
