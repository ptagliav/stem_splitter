# stem-split

**stem-split** is a lightweight, cross-platform C/C++ audio source separation engine and practice DAW built around **ONNX Runtime** and **GTK+ 3**. Designed to run efficiently on desktop systems as well as ARM single-board computers (such as the Raspberry Pi 5), it separates audio tracks into isolated stems and provides real-time playback, pitch/tempo shifting, AI beat tracking, chord detection, synced lyrics, and bass sheet music transcription.

![stem-split GUI Screenshot](screenshot.png)

---

## Features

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
  * Dedicated bass transcription module with score rendering and **PDF** / **MusicXML** export.

---

## Download & Quick Start

Pre-built packages and binaries for **Linux**, **Raspberry Pi**, **Windows**, and **macOS** are available on the [Releases](https://github.com/ptagliav/stem_splitter/releases) page:

* **Linux / Raspberry Pi (`.deb`):** Download `stem-splitter-linux-amd64.deb` or `stem-splitter-raspberry-pi-arm64.deb` and run:
  ```bash
  sudo apt install ./stem-splitter-*.deb
  ```
* **Windows:** Download `stem-splitter-windows-x86_64.zip`, extract it, and run `gui_splitter.exe`.
* **macOS:** Download `stem-splitter-macos.tar.gz`, extract it, and run `./gui_splitter` (requires `gtk+3`, `libsndfile`, `sound-touch`, `onnxruntime`, and `ffmpeg` via Homebrew).

---

## Dependencies

To build both `stem_splitter` and `gui_splitter`, you need:

* `gcc` / `g++` and `make`
* `ffmpeg` (runtime requirement for audio decoding)
* **ONNX Runtime** (C API headers and shared library)
* **libsndfile** (`libsndfile1-dev`)
* **SoundTouch** (`libsoundtouch-dev`)
* **GTK+ 3** (`libgtk-3-dev`)

### Installing dependencies on Debian / Ubuntu / Raspberry Pi OS
```bash
sudo apt update
sudo apt install build-essential pkg-config ffmpeg libsndfile1-dev libsoundtouch-dev libgtk-3-dev
```
*(Ensure ONNX Runtime headers and `libonnxruntime.so` are installed in `/usr/local/include` and `/usr/local/lib`, or adjust `ORT_INC` and `ORT_LIB` in the `Makefile`).*

---

## Building & Installation

Clone the repository and compile both binaries:

```bash
make
```

To install the executables, desktop entry, and icon to `~/.local`:

```bash
make install
```

To uninstall or clean build artifacts:

```bash
make uninstall
make clean
```

---

## ONNX Models

All ONNX models used by `stem_splitter` must be placed **in the exact same directory** as the primary source-separation model (by default `onnx_out/` when launched from the GUI, or the directory of the model passed as the first CLI argument).

Create the `onnx_out` directory and set the base URL variable in your terminal:

* **Linux / macOS (Bash / Zsh):**
  ```bash
  mkdir -p onnx_out && cd onnx_out
  HF="https://huggingface.co"
  ```
* **Windows (PowerShell):**
  ```powershell
  mkdir onnx_out -Force; cd onnx_out
  \$HF = "https://huggingface.co"
  ```
  *(Note: On Windows PowerShell, use `curl.exe` instead of `curl` in the commands below).*

### 1. Audio Source Separation (Stems)
All separation models share the same tensor interface (`mix` input at 44.1 kHz stereo $\rightarrow$ `stems` output). The CLI and GUI automatically detect whether the loaded model outputs 4 or 6 stems.

* **4-Stem Models** (`drums.wav`, `bass.wav`, `other.wav`, `vocals.wav`):
  * `htdemucs_fp16weights.onnx` (~166 MB) — Lightweight FP16-weights version (recommended on Raspberry Pi 5 for faster loading and lower disk usage):
    ```bash
    curl -L -o htdemucs_fp16weights.onnx "\$HF/StemSplitio/htdemucs-onnx/resolve/main/htdemucs_fp16weights.onnx"
    ```
  * `htdemucs.onnx` (~316 MB) — Standard FP32 model:
    ```bash
    curl -L -o htdemucs.onnx "\$HF/StemSplitio/htdemucs-onnx/resolve/main/htdemucs.onnx"
    ```
  * `htdemucs_ft.onnx` (~811 MB) — Fine-tuned version for maximum separation quality:
    ```bash
    curl -L -o htdemucs_ft.onnx "\$HF/smank/htdemucs-onnx/resolve/main/htdemucs_ft.onnx"
    ```

* **6-Stem Models** (`drums.wav`, `bass.wav`, `other.wav`, `vocals.wav`, `guitar.wav`, `piano.wav`):
  * `htdemucs_6s_fp16weights.onnx` (~136 MB) — Lightweight FP16-weights 6-source model:
    ```bash
    curl -L -o htdemucs_6s_fp16weights.onnx "\$HF/StemSplitio/htdemucs-6s-onnx/resolve/main/htdemucs_6s_fp16weights.onnx"
    ```
  * `htdemucs_6s.onnx` (~258 MB) — Standard FP32 6-source model:
    ```bash
    curl -L -o htdemucs_6s.onnx "\$HF/StemSplitio/htdemucs-6s-onnx/resolve/main/htdemucs_6s.onnx"
    ```

### 2. Beat & Downbeat Tracking (AI Metronome)
To generate an accurate `beats.txt` file (used by `gui_splitter` to synchronize the metronome click track and chord grid), download both **Beat This!** ONNX files into `onnx_out/`:

* `logmel.onnx` (~4.4 MB) — Front-end extractor converting 22,050 Hz mono audio into a 128-band Log-Mel spectrogram at 50 fps:
  ```bash
  curl -L -o logmel.onnx "\$HF/nilsbc/beat-this-onnx/resolve/main/logmel.onnx"
  ```
* `beat_this_small0.onnx` (~10.5 MB) — Lightweight beat and downbeat detection model (optimized for ARM CPUs / Raspberry Pi 5):
  ```bash
  curl -L -o beat_this_small0.onnx "\$HF/nilsbc/beat-this-onnx/resolve/main/beat_this_small0.onnx"
  ```

### 3. Auxiliary Models (Transcription)
* `basic_pitch.onnx` (~230 KB) — Polyphonic/monophonic audio-to-MIDI transcription model (pitch, onset, duration, and pitch-bend) for sheet music and MusicXML export:
  ```bash
  curl -L -o basic_pitch.onnx "\$HF/ossia-music/basic-pitch-onnx/resolve/main/nmp.onnx"
  ```

---

## Usage

### Command Line Interface (`stem_splitter`)
Separate an audio file into stems and generate `beats.txt`:
```bash
stem_splitter <path/to/model.onnx> <input_audio_file> <output_directory>
```

Example:
```bash
stem_splitter onnx_out/htdemucs_fp16weights.onnx song.mp3 ./output_stems
```

Generate only `beats.txt` for an already separated song directory (takes ~2 seconds):
```bash
stem_splitter --beats-only onnx_out/htdemucs.onnx ./output_stems
```

### Graphical User Interface (`gui_splitter`)
Launch the desktop application:
```bash
gui_splitter
```
Load any separated song folder (or trigger a new split directly from the UI choosing between 4 or 6 stems and precision mode) to mix stems, adjust tempo and pitch in real time, view chords/lyrics, or export bass transcriptions.

