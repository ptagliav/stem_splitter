# Privacy Policy — Stem Split

**Last updated:** January 2027  
**Developer:** Paolo Tagliavini (`ptagliav`)  
**Contact:** https://github.com

## 1. Overview
**Stem Split** is an offline-first audio separation, multitrack practice workstation, and sheet music transcription application. We respect your privacy and do not collect, sell, rent, or transmit personal data to third-party analytics or advertising servers.

## 2. Audio & File Processing
* **Local On-Device Processing:** All audio decoding, stem separation (HTDemucs ONNX), pitch/tempo stretching, chord detection, and score/tablature generation happen locally on your device.
* **Optional Local Network (LAN) Server Mode:** When you explicitly configure a local IP address for your own desktop/Raspberry Pi companion server, audio files are sent strictly over your private local Wi-Fi network (`LAN`) for separation and returned directly to your device. No data is sent to external cloud servers.

## 3. Network Requests Initiated by the User
The app connects to the internet only when you explicitly trigger one of the following actions:
* Downloading open-source ONNX AI models from Hugging Face (`huggingface.co`).
* Searching synchronized `.lrc` song lyrics via the public LRCLIB API (`lrclib.net`).

## 4. Storage Permissions
Storage access is used solely to read audio files chosen by you, store separated stem tracks in your device's `Music` folder, and export audio mixes (`.wav`, `.flac`, `.m4a`, `.mp3`) or sheet music (`.pdf`, `.musicxml`).

## 5. Children's Privacy
This application does not knowingly collect any personal information from children under the age of 13.
