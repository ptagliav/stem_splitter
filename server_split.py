#!/usr/bin/env python3
import http.server
import socketserver
import os
import subprocess
import threading
import zipfile
import shutil
import json
import urllib.parse
import tempfile

PORT = 8765
BASE_DIR = os.path.dirname(os.path.abspath(__file__))
BIN_PATH = os.path.join(BASE_DIR, "stem_splitter")

state = {"status": "idle", "done": 0, "total": 0, "error": "", "zip_path": ""}
lock = threading.Lock()

def find_model(prefer_6s=False):
    candidates = [
        "htdemucs_6s_fp16weights.onnx", "htdemucs_6s.onnx",
        "htdemucs_fp16weights.onnx", "htdemucs.onnx", "htdemucs_ft.onnx"
    ] if prefer_6s else [
        "htdemucs_fp16weights.onnx", "htdemucs.onnx", "htdemucs_ft.onnx",
        "htdemucs_6s_fp16weights.onnx", "htdemucs_6s.onnx"
    ]
    search_dirs = [BASE_DIR, os.path.join(BASE_DIR, "models"), os.path.expanduser("~/.local/share/stem_splitter")]
    for d in search_dirs:
        for c in candidates:
            p = os.path.join(d, c)
            if os.path.isfile(p):
                return p
    return None

def run_split_job(in_path, prefer_6s):
    global state
    work_dir = tempfile.mkdtemp(prefix="stemsplit_srv_")
    out_dir = os.path.join(work_dir, "out")
    os.makedirs(out_dir, exist_ok=True)
    try:
        model_path = find_model(prefer_6s)
        if not model_path:
            raise RuntimeError("Nessun modello .onnx trovato sul server!")
        if not os.path.isfile(BIN_PATH):
            raise RuntimeError("Binario ./stem_splitter non trovato! Esegui 'make' prima.")

        with lock:
            state.update({"status": "running", "done": 0, "total": 1, "error": "", "zip_path": ""})

        proc = subprocess.Popen(
            [BIN_PATH, model_path, in_path, out_dir],
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1
        )
        for line in proc.stdout:
            line = line.strip()
            if line.startswith("PROG "):
                parts = line.split()
                if len(parts) >= 3:
                    with lock:
                        state["done"] = int(parts[1])
                        state["total"] = max(1, int(parts[2]))
        proc.wait()
        if proc.returncode != 0:
            raise RuntimeError(f"stem_splitter terminato con codice {proc.returncode}")

        zip_path = os.path.join(work_dir, "stems.zip")
        with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_STORED) as zf:
            for fn in os.listdir(out_dir):
                zf.write(os.path.join(out_dir, fn), arcname=fn)

        with lock:
            state.update({"status": "done", "zip_path": zip_path})
    except Exception as e:
        with lock:
            state.update({"status": "error", "error": str(e)})
    finally:
        if os.path.exists(in_path):
            os.remove(in_path)

class SplitHandler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        parsed = urllib.parse.urlparse(self.path)
        if parsed.path == "/ping":
            self.send_response(200)
            self.end_headers()
            self.wfile.write(b"OK")
        elif parsed.path == "/status":
            with lock:
                payload = json.dumps({k: v for k, v in state.items() if k != "zip_path"}).encode()
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.end_headers()
            self.wfile.write(payload)
        elif parsed.path == "/result":
            with lock:
                zp = state.get("zip_path", "")
            if zp and os.path.isfile(zp):
                self.send_response(200)
                self.send_header("Content-Type", "application/zip")
                self.send_header("Content-Length", str(os.path.getsize(zp)))
                self.end_headers()
                with open(zp, "rb") as f:
                    shutil.copyfileobj(f, self.wfile)
            else:
                self.send_response(404)
                self.end_headers()

    def do_POST(self):
        parsed = urllib.parse.urlparse(self.path)
        if parsed.path == "/split":
            qs = urllib.parse.parse_qs(parsed.query)
            prefer_6s = qs.get("stems", ["4"])[0] == "6"
            length = int(self.headers.get("Content-Length", 0))
            fd, tmp_in = tempfile.mkstemp(suffix=".audio")
            with os.fdopen(fd, "wb") as f:
                rem = length
                while rem > 0:
                    chunk = self.rfile.read(min(65536, rem))
                    if not chunk:
                        break
                    f.write(chunk)
                    rem -= len(chunk)
            threading.Thread(target=run_split_job, args=(tmp_in, prefer_6s), daemon=True).start()
            self.send_response(200)
            self.end_headers()
            self.wfile.write(b"STARTED")

class ThreadingHTTPServer(socketserver.ThreadingMixIn, http.server.HTTPServer):
    daemon_threads = True

if __name__ == "__main__":
    print(f"=== StemSplit Server attivo sulla porta {PORT} ===")
    print("Assicurati che ./stem_splitter sia compilato ('make') e i modelli .onnx siano presenti.")
    ThreadingHTTPServer(("0.0.0.0", PORT), SplitHandler).serve_forever()
