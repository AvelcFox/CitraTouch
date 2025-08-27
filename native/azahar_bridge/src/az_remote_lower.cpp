#include "az_remote_lower.hpp"
#include "remote_link.hpp"

#include <algorithm>
#include <atomic>
#include <cstring>

using r3ds::RemoteLink;
using r3ds::TouchEvent;

namespace azrl
{

static uint16_t pack_rgb565(uint8_t r, uint8_t g, uint8_t b)
{
    return static_cast<uint16_t>(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

class LinkHolder
{
public:
    LinkHolder() : link(new RemoteLink) {}
    ~LinkHolder() { delete link; }
    RemoteLink* link;
};

AzRemoteLower& AzRemoteLower::instance()
{
    static AzRemoteLower inst;
    return inst;
}

AzRemoteLower::AzRemoteLower()
    : link(nullptr), negotiatedWidth(320), negotiatedHeight(240), scratch(nullptr), scratchSize(0)
{
}

AzRemoteLower::~AzRemoteLower()
{
    stop();
    delete[] scratch;
}

bool AzRemoteLower::start(uint16_t listenPort)
{
    if (!link)
        link = new RemoteLink();
    const bool ok = link->start(listenPort);
    if (!ok)
        return false;

    link->setTouchCallback([this](const TouchEvent& tev) {
        if (!onStylus)
            return;
        StylusEvent ev;
        ev.state = static_cast<StylusEvent::State>(static_cast<uint8_t>(tev.state));
        ev.x = tev.x;
        ev.y = tev.y;
        ev.pressure = tev.pressure;
        onStylus(ev);
    });
    return true;
}

void AzRemoteLower::stop()
{
    if (link)
    {
        link->stop();
        delete link;
        link = nullptr;
    }
}

void AzRemoteLower::setStylusCallback(StylusCallback callback)
{
    onStylus = std::move(callback);
}

bool AzRemoteLower::ensureRgb565Buffer(size_t bytesNeeded)
{
    if (scratchSize >= bytesNeeded)
        return true;
    delete[] scratch;
    scratch = new uint8_t[bytesNeeded];
    scratchSize = bytesNeeded;
    return true;
}

bool AzRemoteLower::sendFrame(PixelFormat fmt,
                              const uint8_t* data,
                              uint16_t width,
                              uint16_t height,
                              uint32_t frameSequence,
                              uint32_t timestampMicros)
{
    if (!link || !link->hasClient())
        return false;

    if (fmt == PixelFormat::RGB565)
    {
        return link->sendFrameRGB565(data, width, height, frameSequence, timestampMicros);
    }
    else if (fmt == PixelFormat::RGBA8888)
    {
        const size_t n = static_cast<size_t>(width) * height * 2u;
        ensureRgb565Buffer(n);
        uint8_t* out = scratch;
        const uint8_t* in = data;
        for (size_t i = 0, j = 0; j < static_cast<size_t>(width) * height * 4u; ++i, j += 4)
        {
            const uint8_t r = in[j + 0];
            const uint8_t g = in[j + 1];
            const uint8_t b = in[j + 2];
            const uint16_t p = pack_rgb565(r, g, b);
            out[i * 2 + 0] = static_cast<uint8_t>(p & 0xFF);
            out[i * 2 + 1] = static_cast<uint8_t>(p >> 8);
        }
        return link->sendFrameRGB565(out, width, height, frameSequence, timestampMicros);
    }
    return false;
}

void AzRemoteLower::poll(int timeoutMs)
{
    if (link)
        link->poll(timeoutMs);
}

} // namespace azrl

