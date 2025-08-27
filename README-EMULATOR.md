## Emulator integration (Azahar fork)

This branch `emulator` contains setup to integrate remote lower-screen streaming and stylus input into the Azahar emulator fork.

### Layout
- Submodule: `external/azahar` (your fork)
- Native link: `native/host` (UDP protocol + RemoteLink)

### Plan
1. Add Azahar as a git submodule in `external/azahar`
2. Add CMake option in Azahar to enable `REMOTE_LOWER` (off by default)
3. Hook into OpenGL renderer to capture the bottom screen FBO and send as RGB565
4. Hook into HID touch to accept `TOUCH_EVENT` and update stylus state

### Build (placeholder)
Steps will be added once submodule and CMake glue are in place.

