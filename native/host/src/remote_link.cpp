#include "remote_link.hpp"

#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#ifdef _WIN32
#  include <winsock2.h>
#  include <ws2tcpip.h>
using socklen_t = int;
#else
#  include <arpa/inet.h>
#  include <fcntl.h>
#  include <netdb.h>
#  include <netinet/in.h>
#  include <sys/select.h>
#  include <sys/socket.h>
#  include <sys/types.h>
#  include <unistd.h>
#endif

namespace r3ds
{
namespace
{
constexpr uint32_t kMagic = 0x53443352; // 'R3DS' little-endian in memory
constexpr uint8_t kVersion = 0x01;

#if defined(_MSC_VER)
#  pragma pack(push, 1)
#endif
struct Header
{
    uint32_t magic;
    uint8_t version;
    uint8_t type;
    uint16_t flags;
    uint32_t seq;
    uint32_t ts_us;
}
#if !defined(_MSC_VER)
__attribute__((packed))
#endif
;
#if defined(_MSC_VER)
#  pragma pack(pop)
#endif

static_assert(sizeof(Header) == 16, "Header must be 16 bytes");

uint16_t read_le16(const uint8_t* p)
{
    return static_cast<uint16_t>(p[0] | (p[1] << 8));
}

void write_le16(uint8_t* p, uint16_t v)
{
    p[0] = static_cast<uint8_t>(v & 0xFF);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
}

void write_le32(uint8_t* p, uint32_t v)
{
    p[0] = static_cast<uint8_t>(v & 0xFF);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
    p[2] = static_cast<uint8_t>((v >> 16) & 0xFF);
    p[3] = static_cast<uint8_t>((v >> 24) & 0xFF);
}
}

struct RemoteLink::Impl
{
    int sock{-1};
    std::atomic<uint32_t> seq{0};
    std::mutex mtx;
    bool has_client{false};
    sockaddr_storage client_addr{};
    socklen_t client_addrlen{0};
    TouchCallback on_touch;
    uint16_t width{320};
    uint16_t height{240};
    uint16_t chunk_payload{1024};

    bool open_socket(uint16_t port)
    {
#ifdef _WIN32
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
            return false;
#endif
        sock = static_cast<int>(::socket(AF_INET6, SOCK_DGRAM, 0));
        if (sock < 0)
        {
            // Fallback to IPv4
            sock = static_cast<int>(::socket(AF_INET, SOCK_DGRAM, 0));
            if (sock < 0)
                return false;
            sockaddr_in addr4{};
            addr4.sin_family = AF_INET;
            addr4.sin_addr.s_addr = htonl(INADDR_ANY);
            addr4.sin_port = htons(port);
            if (bind(sock, reinterpret_cast<sockaddr*>(&addr4), sizeof(addr4)) != 0)
                return false;
        }
        else
        {
            int on = 1;
            setsockopt(sock, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<char*>(&on), sizeof(on));
            sockaddr_in6 addr6{};
            addr6.sin6_family = AF_INET6;
            addr6.sin6_addr = in6addr_any;
            addr6.sin6_port = htons(port);
            if (bind(sock, reinterpret_cast<sockaddr*>(&addr6), sizeof(addr6)) != 0)
                return false;
        }

#ifndef _WIN32
        // Non-blocking
        int flags = fcntl(sock, F_GETFL, 0);
        fcntl(sock, F_SETFL, flags | O_NONBLOCK);
#endif
        return true;
    }

    void close_socket()
    {
        if (sock >= 0)
        {
#ifdef _WIN32
            closesocket(sock);
            WSACleanup();
#else
            ::close(sock);
#endif
            sock = -1;
        }
    }
};

RemoteLink::RemoteLink() : impl(new Impl) {}
RemoteLink::~RemoteLink()
{
    stop();
    delete impl;
}

bool RemoteLink::start(uint16_t listenPort)
{
    return impl->open_socket(listenPort);
}

void RemoteLink::stop()
{
    impl->close_socket();
}

bool RemoteLink::hasClient() const { return impl->has_client; }

std::string RemoteLink::clientAddress() const
{
    if (!impl->has_client)
        return std::string();

    char host[NI_MAXHOST] = {0};
    char serv[NI_MAXSERV] = {0};
    getnameinfo(reinterpret_cast<const sockaddr*>(&impl->client_addr), impl->client_addrlen,
                host, sizeof(host), serv, sizeof(serv), NI_NUMERICHOST | NI_NUMERICSERV);
    std::string s(host);
    s += ":";
    s += serv;
    return s;
}

void RemoteLink::setTouchCallback(TouchCallback callback)
{
    std::lock_guard<std::mutex> lock(impl->mtx);
    impl->on_touch = std::move(callback);
}

bool RemoteLink::sendFrameRGB565(const uint8_t* rgb565Data,
                                 uint16_t width,
                                 uint16_t height,
                                 uint32_t frameSequence,
                                 uint32_t timestampMicros)
{
    if (!impl->has_client || impl->sock < 0)
        return false;

    const uint32_t total_bytes = static_cast<uint32_t>(width) * static_cast<uint32_t>(height) * 2u;
    const uint16_t chunk_payload = impl->chunk_payload;
    const uint16_t chunks_total = static_cast<uint16_t>((total_bytes + chunk_payload - 1) / chunk_payload);

    uint32_t seq = impl->seq.fetch_add(1, std::memory_order_relaxed);

    std::vector<uint8_t> pkt;
    pkt.resize(sizeof(Header) + 4 + 2 + 2 + 2 + 2 + 1 + 1 + 2 + chunk_payload);

    for (uint16_t chunk_index = 0; chunk_index < chunks_total; ++chunk_index)
    {
        const uint32_t offset = static_cast<uint32_t>(chunk_index) * chunk_payload;
        const uint16_t payload_size = static_cast<uint16_t>(std::min<uint32_t>(chunk_payload, total_bytes - offset));

        Header hdr{};
        hdr.magic = kMagic;
        hdr.version = kVersion;
        hdr.type = static_cast<uint8_t>(PacketType::VideoChunk);
        hdr.flags = 0;
        hdr.seq = seq++;
        hdr.ts_us = timestampMicros;
        std::memcpy(pkt.data(), &hdr, sizeof(Header));

        uint8_t* body = pkt.data() + sizeof(Header);
        write_le32(body + 0, frameSequence);
        write_le16(body + 4, chunk_index);
        write_le16(body + 6, chunks_total);
        write_le16(body + 8, width);
        write_le16(body + 10, height);
        body[12] = 0; // format RGB565
        body[13] = 0; // reserved
        write_le16(body + 14, payload_size);
        std::memcpy(body + 16, rgb565Data + offset, payload_size);

        const size_t send_len = sizeof(Header) + 16 + payload_size;
        sendto(impl->sock, reinterpret_cast<const char*>(pkt.data()), static_cast<int>(send_len), 0,
               reinterpret_cast<sockaddr*>(&impl->client_addr), impl->client_addrlen);
    }
    return true;
}

void RemoteLink::poll(int timeoutMs)
{
    if (impl->sock < 0)
        return;

    fd_set rfds;
    FD_ZERO(&rfds);
    FD_SET(static_cast<unsigned>(impl->sock), &rfds);

    timeval tv{};
    tv.tv_sec = timeoutMs / 1000;
    tv.tv_usec = (timeoutMs % 1000) * 1000;

    int ready = select(impl->sock + 1, &rfds, nullptr, nullptr, &tv);
    if (ready <= 0)
        return;

    uint8_t buf[2048];
    sockaddr_storage src{};
    socklen_t srclen = sizeof(src);
    int n = static_cast<int>(recvfrom(impl->sock, reinterpret_cast<char*>(buf), sizeof(buf), 0,
                                     reinterpret_cast<sockaddr*>(&src), &srclen));
    if (n < static_cast<int>(sizeof(Header)))
        return;

    Header hdr{};
    std::memcpy(&hdr, buf, sizeof(Header));
    if (hdr.magic != kMagic || hdr.version != kVersion)
        return;

    const uint8_t* body = buf + sizeof(Header);

    if (hdr.type == static_cast<uint8_t>(PacketType::HelloClient))
    {
        // Accept client and respond with HELLO_HOST
        {
            std::lock_guard<std::mutex> lock(impl->mtx);
            impl->client_addr = src;
            impl->client_addrlen = srclen;
            impl->has_client = true;
            // Negotiate chunk size very simply: keep default 1024
        }

        // Send HELLO_HOST
        std::vector<uint8_t> pkt(sizeof(Header) + 2 + 2 + 1 + 1);
        Header rh{};
        rh.magic = kMagic;
        rh.version = kVersion;
        rh.type = static_cast<uint8_t>(PacketType::HelloHost);
        rh.flags = 0;
        rh.seq = impl->seq.fetch_add(1);
        rh.ts_us = 0;
        std::memcpy(pkt.data(), &rh, sizeof(Header));
        uint8_t* b = pkt.data() + sizeof(Header);
        write_le16(b + 0, impl->width);
        write_le16(b + 2, impl->height);
        b[4] = 0; // RGB565
        b[5] = 10; // 2^10 = 1024 payload
        sendto(impl->sock, reinterpret_cast<const char*>(pkt.data()), static_cast<int>(pkt.size()), 0,
               reinterpret_cast<sockaddr*>(&impl->client_addr), impl->client_addrlen);
        return;
    }
    else if (hdr.type == static_cast<uint8_t>(PacketType::TouchEvent))
    {
        if (n < static_cast<int>(sizeof(Header) + 1 + 2 + 2 + 1))
            return;
        TouchEvent ev{};
        ev.state = static_cast<TouchEvent::State>(body[0]);
        ev.x = read_le16(body + 1);
        ev.y = read_le16(body + 3);
        ev.pressure = body[5];

        TouchCallback cb;
        {
            std::lock_guard<std::mutex> lock(impl->mtx);
            cb = impl->on_touch;
        }
        if (cb)
            cb(ev);
        return;
    }
}

} // namespace r3ds

