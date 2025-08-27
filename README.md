## Citra Lower Screen Remote (MVP)

Streams the Nintendo 3DS lower screen (from the Citra emulator) to a phone over Wi‑Fi and maps phone touches back to mouse clicks on Linux (X11/XTest). Built as a lightweight bridge server + web client.

### Features
- Live streaming of a configured desktop region (the Citra lower screen)
- Phone web app to display the stream and send touch/mouse events
- Touch-to-mouse injection on Linux via X11/XTest (click, drag)

### Requirements
- Linux with X11 (Wayland not supported yet)
- Python 3.10+
- Citra running with the lower screen visible on your desktop

### Quick start
```bash
cd /workspace
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
python server/main.py
```

Open the phone browser to `http://<PC_IP>:8765/` on the same network.

### Configure capture region
Edit `config.json` to match the on-screen position and size of the lower screen window region:

```json
{
  "capture_region": { "x": 100, "y": 600, "width": 400, "height": 240 },
  "fps": 24,
  "jpeg_quality": 65,
  "host": "0.0.0.0",
  "port": 8765
}
```

You can use a screenshot tool to measure the lower screen rectangle.

### Controls
- Tap = left click
- Drag = left click and hold

### Notes
- This MVP does not integrate inside Citra; it captures the desktop region. A proper plugin can be built later leveraging Citra's renderer hooks to extract the lower screen framebuffer directly and a socket IPC to the phone.
- Wayland is not supported. Use an Xorg session.

### Troubleshooting
- If you get `cannot open display`, ensure you are running under Xorg and `DISPLAY` is set (e.g., `:0`).
- If the phone shows a black screen, verify `capture_region` is correct and Citra's lower screen is visible.
- For high latency, try lowering `fps` or `jpeg_quality` in `config.json`.

# CitraTouch