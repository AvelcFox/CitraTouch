## Remote Lower Screen Protocol (v1)

Low-latency, connectionless UDP protocol between Host (Citra-side module) and Client (phone). Optimized for 320x240 lower-screen streaming with native stylus input.

### Transport
- UDP over IPv4/IPv6
- Default host listen port: 7777
- Client sends `HELLO_CLIENT` to host IP:port; host replies `HELLO_HOST` and begins streaming
- All packets begin with a fixed header

### Packet header (16 bytes)
```
magic:    4 bytes  "R3DS" (0x52 0x33 0x44 0x53)
version:  1 byte   0x01
type:     1 byte   enum PacketType
flags:    2 bytes  bitfield, currently 0
seq:      4 bytes  uint32, per-packet sequence number (wraps)
ts_us:    4 bytes  uint32, timestamp microseconds modulo 2^32
```

### Packet types
- 0x01 `HELLO_CLIENT`
  - Client → Host
  - Body:
    - `u16 client_port` (for return path if NAT hairpin)
    - `u8 fmt_rgb565_supported` (0/1)
    - `u8 reserved`
    - `u16 mtu_hint` (e.g., 1200)
    - `u16 max_fps` (e.g., 60)

- 0x02 `HELLO_HOST`
  - Host → Client
  - Body:
    - `u16 width` (e.g., 320)
    - `u16 height` (e.g., 240)
    - `u8 chosen_format` (0 = RGB565)
    - `u8 chunk_payload_bytes_log2` (e.g., 10 for 1024, 11 for 2048)

- 0x10 `VIDEO_CHUNK`
  - Host → Client
  - Body:
    - `u32 frame_seq`
    - `u16 chunk_index`
    - `u16 chunks_total`
    - `u16 width`
    - `u16 height`
    - `u8 format` (0 = RGB565)
    - `u8 reserved`
    - `u16 payload_size`
    - `payload[payload_size]`

- 0x20 `TOUCH_EVENT`
  - Client → Host
  - Body:
    - `u8 state` (0 = down, 1 = move, 2 = up)
    - `u16 x` (0..319)
    - `u16 y` (0..239)
    - `u8 pressure` (0..255, usually 255 for down/move, 0 for up)

### Video format
- RGB565, little-endian, tightly packed, row-major
- Full frame size = `width * height * 2` bytes
- Fragmented into chunks sized by negotiated `chunk_payload_bytes`

### Timing
- `ts_us` in header is capture/send time modulo 2^32 microseconds
- Client can compute inter-arrival jitter; no strict sync required

### Reliability
- UDP with small chunk size to avoid fragmentation (suggest 1024–1200 payload)
- Loss tolerance: lower screen tolerates occasional loss; client discards incomplete frames after timeout (e.g., 33 ms)
- Optional: client may send `NACK` (type 0x30) listing missing chunk indices for the latest frame; not required for v1

### Coordinate system
- Touch: ALWAYS logical 320x240 space. Client sends `x,y` in 0..319,0..239 независимо от фактического разрешения видеокадра или масштабирования.
- Видео: хост волен отправлять любой размер кадра (например, 320x240, 640x480 для x2, 960x720 для x3 и т.д.). Клиент отображает кадр с сохранением пропорций, но координаты тача всегда интерпретируются как 320x240 и маппятся на эмульрованную панель.
- Если хост шлёт не 320x240, он всё равно приводит тач к логическому 320x240 внутри эмулятора.

