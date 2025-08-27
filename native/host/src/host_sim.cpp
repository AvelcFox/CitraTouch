#include "remote_link.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <thread>
#include <vector>
#include <iostream>

using namespace std::chrono;

static void generate_test_frame(std::vector<uint8_t>& buf, uint16_t w, uint16_t h, uint32_t t)
{
    buf.resize(w * h * 2);
    for (uint16_t y = 0; y < h; ++y)
    {
        for (uint16_t x = 0; x < w; ++x)
        {
            float fx = static_cast<float>(x) / w;
            float fy = static_cast<float>(y) / h;
            float v = 0.5f + 0.5f * std::sin((fx + fy + (t % 1000) / 1000.0f) * 6.28318f);
            uint8_t r = static_cast<uint8_t>(v * 31.0f);
            uint8_t g = static_cast<uint8_t>(v * 63.0f);
            uint8_t b = static_cast<uint8_t>(v * 31.0f);
            uint16_t rgb565 = (r << 11) | (g << 5) | b;
            size_t idx = (y * w + x) * 2;
            buf[idx + 0] = static_cast<uint8_t>(rgb565 & 0xFF);
            buf[idx + 1] = static_cast<uint8_t>((rgb565 >> 8) & 0xFF);
        }
    }
}

int main()
{
    r3ds::RemoteLink link;
    if (!link.start(7777))
    {
        std::cerr << "Failed to start UDP listener on 7777\n";
        return 1;
    }

    link.setTouchCallback([](const r3ds::TouchEvent& ev) {
        const char* st = (ev.state == r3ds::TouchEvent::State::Down) ? "down" : (ev.state == r3ds::TouchEvent::State::Move) ? "move" : "up";
        std::cout << "touch " << st << " x=" << ev.x << " y=" << ev.y << " p=" << (int)ev.pressure << "\n";
    });

    std::vector<uint8_t> frame;
    uint16_t w = 320, h = 240;
    uint32_t frame_seq = 0;

    std::cout << "Waiting for client... send HELLO from mobile app to <host_ip>:7777\n";

    auto start = high_resolution_clock::now();
    while (true)
    {
        link.poll(10);
        auto now = high_resolution_clock::now();
        auto elapsed = duration_cast<milliseconds>(now - start).count();
        if (elapsed >= 33)
        {
            start = now;
            generate_test_frame(frame, w, h, frame_seq);
            uint32_t ts_us = static_cast<uint32_t>(duration_cast<microseconds>(now.time_since_epoch()).count());
            link.sendFrameRGB565(frame.data(), w, h, frame_seq++, ts_us);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

