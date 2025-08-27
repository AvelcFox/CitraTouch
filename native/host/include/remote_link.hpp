#pragma once

#include <cstdint>
#include <functional>
#include <string>

struct sockaddr_storage;

namespace r3ds
{
enum class PacketType : uint8_t
{
    HelloClient = 0x01,
    HelloHost   = 0x02,
    VideoChunk  = 0x10,
    TouchEvent  = 0x20,
};

struct TouchEvent
{
    enum class State : uint8_t { Down = 0, Move = 1, Up = 2 };
    State state;
    uint16_t x;
    uint16_t y;
    uint8_t pressure;
};

class RemoteLink
{
public:
    using TouchCallback = std::function<void(const TouchEvent&)>;

    RemoteLink();
    ~RemoteLink();

    bool start(uint16_t listenPort);
    void stop();

    bool hasClient() const;
    std::string clientAddress() const;

    void setTouchCallback(TouchCallback callback);

    // Send one RGB565 frame (width x height x 2 bytes) fragmented into UDP chunks
    bool sendFrameRGB565(const uint8_t* rgb565Data,
                         uint16_t width,
                         uint16_t height,
                         uint32_t frameSequence,
                         uint32_t timestampMicros);

    // Poll network for incoming packets and dispatch touch events
    void poll(int timeoutMs);

private:
    struct Impl;
    Impl* impl;
};
} // namespace r3ds

