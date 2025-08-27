#pragma once

#include <cstdint>
#include <functional>

namespace r3ds { class RemoteLink; struct TouchEvent; }

namespace azrl
{
enum class PixelFormat : uint8_t
{
    RGB565,
    RGBA8888,
};

struct StylusEvent
{
    enum class State : uint8_t { Down = 0, Move = 1, Up = 2 };
    State state;
    uint16_t x; // logical 320.. or video pixels depending on negotiation
    uint16_t y;
    uint8_t pressure; // 0..255
};

// Simple bridge to be linked into Azahar. Thread-safe for typical usage:
// - sendFrame* from render thread
// - poll from a service thread or main loop
class AzRemoteLower
{
public:
    using StylusCallback = std::function<void(const StylusEvent&)>;

    static AzRemoteLower& instance();

    // Start UDP listener (default port 7777). Returns false on socket failure
    bool start(uint16_t listenPort = 7777);
    void stop();

    // Set callback to inject stylus into emulator (HID)
    void setStylusCallback(StylusCallback callback);

    // Send a bottom-screen frame; converts to RGB565 if needed
    bool sendFrame(PixelFormat fmt,
                   const uint8_t* data,
                   uint16_t width,
                   uint16_t height,
                   uint32_t frameSequence,
                   uint32_t timestampMicros);

    // Poll network to process HELLO and TOUCH_EVENT
    void poll(int timeoutMs = 0);

private:
    AzRemoteLower();
    ~AzRemoteLower();
    AzRemoteLower(const AzRemoteLower&) = delete;
    AzRemoteLower& operator=(const AzRemoteLower&) = delete;

    bool ensureRgb565Buffer(size_t bytesNeeded);

private:
    r3ds::RemoteLink* link;
    StylusCallback onStylus;
    uint16_t negotiatedWidth;
    uint16_t negotiatedHeight;
    // scratch buffer for RGBA->RGB565 conversion
    uint8_t* scratch;
    size_t scratchSize;
};
}

