## Citra Lower Screen Remote (Native, low-latency)

Native protocol and clients for streaming the Nintendo 3DS lower screen from Citra to a phone (iOS/Android) with true stylus input back to the emulator. Cross-platform mobile app built with Flutter; host-side native C++ library meant to be integrated into Citra. Includes a standalone host simulator for development.

### Features
- Live streaming of a configured desktop region (the Citra lower screen)
- Phone web app to display the stream and send touch/mouse events
- Touch-to-mouse injection on Linux via X11/XTest (click, drag)

### Requirements
- Host: Windows/Linux/macOS (simulator). For real integration: Citra build environment (C++)
- Mobile: Flutter (3.22+), Android Studio or Xcode as needed

### Build (host simulator)
```bash
cd /workspace
cmake -S native -B build
cmake --build build --config Release
./build/host/host_sim
```

The simulator generates a synthetic 320x240 RGB565 stream and accepts touch events.

### Controls
- Tap = left click
- Drag = left click and hold

### Mobile (Flutter) quick start
```bash
cd /workspace/mobile/flutter
flutter pub get
flutter run -d <device>
```
In the app, enter the host PC IP and port `7777`, tap Connect. You should see the simulator pattern update and be able to send touch.

### Protocol
See `protocol/PROTOCOL.md` for the wire format (UDP, chunked RGB565 frames, native touch events).

### Next steps
- Integrate `native/host` library into Citra to grab the lower-screen framebuffer and inject touches into emulated input.
- Optional reliability (NACKs) and H.264 mode if needed.

# CitraTouch