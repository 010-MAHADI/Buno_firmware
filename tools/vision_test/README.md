# Laptop camera vision test

This is host-only tooling under `tools/`; it is not part of either firmware build.

The XiaoZhi server already has `POST /mcp/vision/explain`, but its Gemini VLLM
adapter appends an instruction to answer in Chinese. The Buno laptop test uses
the small repo-local `server/vision_proxy.py` instead, which sends a single
user-requested JPEG directly to Gemini and preserves the prompt language. The
proxy reads `GEMINI_API_KEY` only from `server/.env` and binds to localhost.
It does not print, log, or return the key.

Install the camera dependency from PyPI into the F: drive, using the existing
F-drive Python 3.12 runtime:

```powershell
$packages = 'F:\Buno-Tools\vision_test\packages'
$python = 'F:\Buno-Tools\xiaozhi-esp32-server\main\xiaozhi-server\.venv\Scripts\python.exe'
$env:TEMP = 'F:\Buno-Tools\tmp'
$env:TMP = 'F:\Buno-Tools\tmp'
& $python -m pip install --target $packages 'opencv-python==4.12.0.88'
$env:PYTHONPATH = $packages
```

In one terminal, start the proxy from the repository root:

```powershell
python server\vision_proxy.py
```

In another terminal:

```powershell
$env:PYTHONPATH = 'F:\Buno-Tools\vision_test\packages'
& 'F:\Buno-Tools\xiaozhi-esp32-server\main\xiaozhi-server\.venv\Scripts\python.exe' tools\vision_test\camera_vision_test.py
```

The window logs face bounding boxes in frame-pixel coordinates (top-left
origin) or `no face detected` once per second. Press `V` to send exactly one
current JPEG; the default prompt asks in Bangla and Gemini's non-empty response
is printed. Press `Q` to stop. Use `--camera N` to select another camera or
`--prompt "..."` to change the question. No periodic images are uploaded.

The existing XiaoZhi server may remain stopped during this laptop-only test;
the proxy is separate and does not modify upstream server code or firmware.
ESP-A USB-UVC enumeration, camera recognition, and G8 remain hardware-pending.
