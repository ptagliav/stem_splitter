# Stem Splitter & Cassette 4-Stem Deck

**Stem Splitter** is a fast, native C/C++ audio stem separator and multi-track practice deck powered by **ONNX Runtime**, **GTK3**, **PulseAudio**, and **SoundTouch**.

![Stem Splitter Screenshot](screenshot.png)


## Download & Quick Start

Pre-built packages and binaries for **Linux**, **Raspberry Pi**, **Windows**, and **macOS** are available on the [Releases](https://github.com/ptagliav/stem_splitter/releases) page:

* **Linux / Raspberry Pi (`.deb`):** Download `stem-splitter-linux-amd64.deb` or `stem-splitter-raspberry-pi-arm64.deb` and run:
  ```bash
  sudo apt install ./stem-splitter-*.deb
  ```
* **Windows:** Download `stem-splitter-windows-x86_64.zip`, extract it, and run `gui_splitter.exe`.
* **macOS:** Download `stem-splitter-macos.tar.gz`, extract it, and run `./gui_splitter` (requires `gtk+3`, `libsndfile`, `sound-touch`, `onnxruntime`, and `ffmpeg` via Homebrew).


## AI Model Setup

Place your 4-stem Demucs ONNX model at `onnx_out/htdemucs.onnx` before running stem separation.

## Features

* **4-Stem AI Separation:** Splits audio tracks into *Drums*, *Bass*, *Other*, and *Vocals* via `onnxruntime` and `ffmpeg`.
* **4-Track Deck & Mixer:** Solo, mute, loop, BPM/key detection, and real-time pitch/tempo shifting (`SoundTouch`).
* **Bass Transcription & Chord Grid:** Automatic bass pitch tracking with staff/tablature rendering (MusicXML/PDF export) and synced LRC lyrics.

## Build from Source

```bash
sudo apt update && sudo apt install build-essential pkg-config libgtk-3-dev libpulse-dev libsndfile1-dev libsoundtouch-dev libonnxruntime-dev ffmpeg
make && make install
```

## License

Released under the **MIT License**.

