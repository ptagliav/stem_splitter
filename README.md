# stem-split

**stem-split** is a lightweight, cross-platform C/C++ audio source separation engine and practice DAW built around **ONNX Runtime** and **GTK+ 3**. Designed to run efficiently on desktop systems as well as ARM single-board computers (such as the Raspberry Pi 5), it separates audio tracks into isolated stems and provides real-time playback, pitch/tempo shifting, AI beat tracking, chord detection, synced lyrics, and neural bass sheet music transcription.

![stem-split GUI Screenshot](screenshot.png)

---

## Features

* **Built-in AI Model Manager & App Updater:**
  * Automatically detects missing AI models on startup and lets you download or update individual models (or the full recommended bundle) with one click from **☰ Menu ▾ → Gestione & Download Modelli AI...**
  * Checks GitHub Releases for newer versions of **stem-split** automatically at launch or on demand.
* **CLI Separation Engine (`stem_splitter`):**
  * Separates audio files into **4 stems** (`drums`, `bass`, `other`, `vocals`) or **6 stems** (`+ guitar`, `piano`) using Hybrid Transformer Demucs ONNX models.
  * Automatically extracts beat and downbeat timestamps (`beats.txt`) using **Beat This!** ONNX models.
  * Supports `--beats-only` mode to quickly generate `beats.txt` for existing stem folders without re-running separation.
  * Memory-optimized ONNX Runtime configuration suitable for low-RAM ARM devices.
* **Desktop Practice DAW (`gui_splitter`):**
  * Multitrack mixer with per-stem volume, mute, solo, and waveform visualization (dynamically adapts to 4 or 6 stems).
  * Real-time time-stretching and pitch-shifting powered by **SoundTouch**.
  * Sample-accurate metronome synchronized with AI-detected beats and downbeats.
  * Automatic key detection, beat-aligned chord grid, and LRC synced lyrics viewer.
  * Neural bass transcription powered by **Basic Pitch** (`basic_pitch.onnx`) with real-time score/tab rendering and **PDF** / **MusicXML** export.

---

## Download & Quick Start

Pre-built packages and binaries for **Linux**, **Raspberry Pi**, **Windows**, and **macOS** are available on the [Releases](https://github.com/ptagliav/stem_splitter/releases) page:

* **Linux / Raspberry Pi (`.deb`):** Download `stem-splitter-linux-amd64.deb` or `stem-splitter-raspberry-pi-arm64.deb` and run:
  ```bash
  sudo apt install ./stem-splitter-*.deb
  ```
* **Windows:** Download `stem-splitter-windows-x86_64.zip` (standalone bundle including GTK3, ONNX Runtime, and FFmpeg), extract it, and double-click `gui_splitter.exe`.
* **macOS:** Download `stem-splitter-macos.tar.gz`, extract it, and run `./gui_splitter` (requires `gtk+3`, `libsndfile`, `sound-touch`, `onnxruntime`, and `ffmpeg` via Homebrew).

---

## Building from Source

### Dependencies
To build both `stem_splitter` and `gui_splitter` from source, you need:
* `gcc` / `g++` and `make`
* `ffmpeg` and `curl` (runtime requirements for audio decoding and model downloads)
* **ONNX Runtime** (C API headers and shared library)
* **libsndfile** (`libsndfile1-dev`)
* **SoundTouch** (`libsoundtouch-dev`)
* **GTK+ 3** (`libgtk-3-dev`)

On **Debian / Ubuntu / Raspberry Pi OS**:
```bash
sudo apt update
sudo apt install build-essential pkg-config ffmpeg curl libsndfile1-dev libsoundtouch-dev libgtk-3-dev
```
*(Ensure ONNX Runtime headers and `libonnxruntime.so` are installed in `/usr/local/include` and `/usr/local/lib`, or adjust `ORT_INC` and `ORT_LIB` in the `Makefile`).*

### Compile & Install
```bash
make
make install
```

To uninstall or clean build artifacts:
```bash
make uninstall
make clean
```

---

## ONNX Models

### Automatic Download (Recommended)
When you launch `gui_splitter` for the first time, it automatically opens the **Gestione & Download Modelli AI** window if no separation models are found in `onnx_out/`. You can click **⚡ Scarica Set Consigliato** to download the recommended 4-stem, 6-stem, Beat This!, and Basic Pitch models automatically, or open the manager anytime from **☰ Menu ▾**.

### Manual Download (CLI)
If you prefer downloading models manually into `onnx_out/`, create the directory and set the base URL variable first:

* **Linux / macOS (Bash / Zsh):**
  ```bash
  mkdir -p onnx_out && cd onnx_out
  HF="https://huggingface.co"
  ```
* **Windows (PowerShell — use `curl.exe` instead of `curl`):**
  ```powershell
  mkdir onnx_out -Force; cd onnx_out
  \$HF = "https://huggingface.co"
  ```

1. **4-Stem Models** (`drums.wav`, `bass.wav`, `other.wav`, `vocals.wav`):
   * `htdemucs_fp16weights.onnx` (~166 MB, recommended on Raspberry Pi 5):
     ```bash
     curl -L -o htdemucs_fp16weights.onnx "\$HF/StemSplitio/htdemucs-onnx/resolve/main/htdemucs_fp16weights.onnx"
     ```
   * `htdemucs.onnx` (~316 MB, standard FP32):
     ```bash
     curl -L -o htdemucs.onnx "\$HF/StemSplitio/htdemucs-onnx/resolve/main/htdemucs.onnx"
     ```
   * `htdemucs_ft.onnx` (~811 MB, fine-tuned):
     ```bash
     curl -L -o htdemucs_ft.onnx "\$HF/smank/htdemucs-onnx/resolve/main/htdemucs_ft.onnx"
     ```

2. **6-Stem Models** (`drums.wav`, `bass.wav`, `other.wav`, `vocals.wav`, `guitar.wav`, `piano.wav`):
   * `htdemucs_6s_fp16weights.onnx` (~136 MB, recommended FP16):
     ```bash
     curl -L -o htdemucs_6s_fp16weights.onnx "\$HF/StemSplitio/htdemucs-6s-onnx/resolve/main/htdemucs_6s_fp16weights.onnx"
     ```
   * `htdemucs_6s.onnx` (~258 MB, standard FP32):
     ```bash
     curl -L -o htdemucs_6s.onnx "\$HF/StemSplitio/htdemucs-6s-onnx/resolve/main/htdemucs_6s.onnx"
     ```

3. **Beat & Downbeat Tracking (AI Metronome):**
   * `logmel.onnx` (~4.4 MB):
     ```bash
     curl -L -o logmel.onnx "\$HF/nilsbc/beat-this-onnx/resolve/main/logmel.onnx"
     ```
   * `beat_this_small0.onnx` (~10.5 MB):
     ```bash
     curl -L -o beat_this_small0.onnx "\$HF/nilsbc/beat-this-onnx/resolve/main/beat_this_small0.onnx"
     ```

4. **Bass Transcription (Basic Pitch):**
   * `basic_pitch.onnx` (~230 KB):
     ```bash
     curl -L -o basic_pitch.onnx "\$HF/ossia-music/basic-pitch-onnx/resolve/main/nmp.onnx"
     ```

---

## Usage

### Graphical User Interface (`gui_splitter`)
```bash
gui_splitter
```
Use **☰ Menu ▾** to manage AI models, check for app updates, separate a new song (4 or 6 stems), load songs from your library, view synced chords/lyrics, or export bass transcriptions to **PDF** and **MusicXML**.

### Command Line Interface (`stem_splitter`)
Separate an audio file into stems and generate `beats.txt`:
```bash
stem_splitter <path/to/model.onnx> <input_audio_file> <output_directory>
```

Generate only `beats.txt` for an already separated song directory (~2 seconds):
```bash
stem_splitter --beats-only onnx_out/htdemucs.onnx ./output_stems
```

