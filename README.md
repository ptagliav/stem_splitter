# stem-split

A cross-platform audio separation engine and practice workstation written in C/C++, powered by **ONNX Runtime** and **GTK+ 3**, optimized for both desktop PCs and ARM boards like Raspberry Pi.

![stem-split GUI](screenshot.png)

## Key Features

* **AI Stem Separation (4 or 6 Tracks):** Isolates drums, bass, vocals, other, guitar, and piano using Demucs ONNX models.
* **AI Sheet Music & Tablature for 5 Instruments:** Real-time notation and synced playback for **Drums**, **Bass**, **Vocals** (with LRC karaoke text), **Guitar** (Lead & Rhythm), and **Piano** (Grand Staff), with **PDF** (4 bars per system) and **MusicXML** export.
* **Interactive Multitrack Mixer:** Per-track volume, mute, solo, quick score shortcut (`♫`), **1x–8x mouse-wheel zoom**, horizontal panning, and **A–B loop markers** (`IN`/`OUT`).
* **Tempo, Pitch & AI Metronome:** Independent time-stretching and pitch-shifting via **SoundTouch**, beat-aligned chord grid, and synced click track.
* **Multilingual UI & Hover Tooltips:** Available in **English, Italian, French, and Spanish** with descriptive tooltips on every control.
* **Built-in Model Manager & Updater:** One-click ONNX model downloads and automatic update checks via [GitHub Releases](https://github.com/ptagliav/stem_splitter/releases).

## Installation & Build

* **Pre-built Binaries:** Download ready-to-use packages for Linux (`.deb`), Raspberry Pi ARM64, Windows (`.zip`), and macOS from [GitHub Releases](https://github.com/ptagliav/stem_splitter/releases).
* **Build from Source (Debian / Ubuntu / Raspberry Pi OS):**
  ```bash
  sudo apt install build-essential pkg-config ffmpeg curl libsndfile1-dev libsoundtouch-dev libgtk-3-dev
  make && make install
  ```

## Quick Usage

* **Graphical Interface:** Launch `gui_splitter`, download the recommended ONNX models from the menu, and load or split a track.
* **Command Line:**
  ```bash
  stem_splitter <model.onnx> <input_audio> <output_folder>
  stem_splitter --beats-only onnx_out/htdemucs.onnx ./stems_folder
  ```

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
  $HF = "https://huggingface.co"
  ```

1. **4-Stem Models** (`drums.wav`, `bass.wav`, `other.wav`, `vocals.wav`):
   * `htdemucs_fp16weights.onnx` (~166 MB, recommended on Raspberry Pi 5):
     ```bash
     curl -L -o htdemucs_fp16weights.onnx "$HF/StemSplitio/htdemucs-onnx/resolve/main/htdemucs_fp16weights.onnx"
     ```
   * `htdemucs.onnx` (~316 MB, standard FP32):
     ```bash
     curl -L -o htdemucs.onnx "$HF/StemSplitio/htdemucs-onnx/resolve/main/htdemucs.onnx"
     ```
   * `htdemucs_ft.onnx` (~811 MB, fine-tuned):
     ```bash
     curl -L -o htdemucs_ft.onnx "$HF/smank/htdemucs-onnx/resolve/main/htdemucs_ft.onnx"
     ```

2. **6-Stem Models** (`drums.wav`, `bass.wav`, `other.wav`, `vocals.wav`, `guitar.wav`, `piano.wav`):
   * `htdemucs_6s_fp16weights.onnx` (~136 MB, recommended FP16):
     ```bash
     curl -L -o htdemucs_6s_fp16weights.onnx "$HF/StemSplitio/htdemucs-6s-onnx/resolve/main/htdemucs_6s_fp16weights.onnx"
     ```
   * `htdemucs_6s.onnx` (~258 MB, standard FP32):
     ```bash
     curl -L -o htdemucs_6s.onnx "$HF/StemSplitio/htdemucs-6s-onnx/resolve/main/htdemucs_6s.onnx"
     ```

3. **Beat & Downbeat Tracking (AI Metronome):**
   * `logmel.onnx` (~4.4 MB):
     ```bash
     curl -L -o logmel.onnx "$HF/nilsbc/beat-this-onnx/resolve/main/logmel.onnx"
     ```
   * `beat_this_small0.onnx` (~10.5 MB):
     ```bash
     curl -L -o beat_this_small0.onnx "$HF/nilsbc/beat-this-onnx/resolve/main/beat_this_small0.onnx"
     ```

4. **Multi-Instrument Transcription (Basic Pitch):**
   * `basic_pitch.onnx` (~230 KB):
     ```bash
     curl -L -o basic_pitch.onnx "$HF/ossia-music/basic-pitch-onnx/resolve/main/nmp.onnx"
     ```

---

## Usage

### Graphical User Interface (`gui_splitter`)
```bash
gui_splitter
```
Use **☰ Menu ▾** to manage AI models, check for app updates, separate a new song (4 or 6 stems), load songs from your library, view synced chords/lyrics, or export instrument scores & tabs to **PDF** and **MusicXML**.

### Command Line Interface (`stem_splitter`)
Separate an audio file into stems and generate `beats.txt`:
```bash
stem_splitter <path/to/model.onnx> <input_audio_file> <output_directory>
```

Generate only `beats.txt` for an already separated song directory (~2 seconds):
```bash
stem_splitter --beats-only onnx_out/htdemucs.onnx ./output_stems
```


## Android Version (Tablet & Smartphone)

The Android app shares the exact same native **C/C++ DSP engine** (`miniaudio`, `SoundTouch`, `libsndfile`, `ONNX Runtime`) as the desktop workstation, providing a touch-optimized multitrack mixer, live waveforms, LED VU-meters, real-time synced sheet music/tablature, LRC karaoke lyrics, and multi-format export (**WAV, FLAC, AAC/M4A, MP3, PDF, MusicXML**).

### Hardware Requirements & AI Split Modes

* **Devices with 8 GB RAM or more (Stand-Alone Mode):**
  Can download the HTDemucs ONNX models and run AI stem separation **100% locally on-device** without a computer.
* **Devices with less than 8 GB RAM (Remote PC/Pi Server Mode — Required for AI Split):**
  Because HTDemucs requires ~3 GB of free RAM during inference, tablets/phones with **less than 8 GB of RAM** must offload the AI separation to a PC, Mac, or Raspberry Pi on the same Wi-Fi network:
  1. On your computer, enable **📱 Server Tablet** from the top bar of `gui_splitter` (or run `./stem_splitter --server` from the terminal).
  2. On the Android app, tap **AI SPLIT** → **SERVER PI / PC** → **CERCA** (auto-discovers your computer on the local network) and select your audio file.
  3. Once separated, the stems and beat grid are automatically transferred to the tablet for offline playback, practice, and sheet music viewing.
