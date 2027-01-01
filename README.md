# Gem Reverb Linux
Real-time reverb for system audio (ALSA), with GTK and Qt builds.

## Use
1. `sudo apt install ./gem-reverb-linux_*-gtk.deb` (or `-qt.deb`).
2. In your sound settings, send audio **to the "Loopback" device** (device 0).
3. Open the app and pick your real speakers or headphones under **Output**.

Without PulseAudio or PipeWire, put this in `~/.asoundrc`:

    pcm.!default { type plug; slave.pcm "hw:Loopback,0" }

Closing the app stops the audio path, so switch your output back to the speakers.
If the output reports "busy", another program or the sound server is holding it.

## Build
Push to GitHub and download the packages from the Actions run, or run `sh build.sh`.
