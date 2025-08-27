import 'dart:async';
import 'dart:io';
import 'dart:math' as math;
import 'dart:typed_data';
import 'dart:ui' as ui;

import 'package:flutter/material.dart';

void main() {
  runApp(const R3DSApp());
}

class R3DSApp extends StatelessWidget {
  const R3DSApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'R3DS Client',
      theme: ThemeData.dark(),
      home: const ClientPage(),
    );
  }
}

class ClientPage extends StatefulWidget {
  const ClientPage({super.key});

  @override
  State<ClientPage> createState() => _ClientPageState();
}

class _ClientPageState extends State<ClientPage> {
  RawDatagramSocket? _sock;
  InternetAddress? _host;
  final TextEditingController _ipController = TextEditingController(text: '192.168.1.10');
  final TextEditingController _portController = TextEditingController(text: '7777');

  int _width = 320;
  int _height = 240;
  int _chunkPayloadLog2 = 10;
  static const int _logicalW = 320;
  static const int _logicalH = 240;

  int _expectChunks = 0;
  int _gotChunks = 0;
  int _currentFrameSeq = -1;
  late Uint8List _frameBuf;

  ui.Image? _image;
  bool _connected = false;
  bool _touchVideoPixels = false; // off by default

  static const int headerSize = 16;
  static const int typeHelloClient = 0x01;
  static const int typeHelloHost = 0x02;
  static const int typeVideoChunk = 0x10;
  static const int typeTouchEvent = 0x20;

  @override
  void initState() {
    super.initState();
  }

  @override
  void dispose() {
    _sock?.close();
    _ipController.dispose();
    _portController.dispose();
    super.dispose();
  }

  Future<void> _connect() async {
    final host = InternetAddress(_ipController.text.trim());
    final port = int.tryParse(_portController.text.trim()) ?? 7777;
    final sock = await RawDatagramSocket.bind(InternetAddress.anyIPv4, 0);
    setState(() {
      _sock = sock;
      _host = host;
    });
    sock.listen(_onSocket);

    final hello = BytesBuilder();
    hello.add(_makeHeader(typeHelloClient, 0, 0));
    final body = BytesBuilder();
    body.add(_le16(sock.port));
    body.add([1]); // rgb565 supported
    body.add([_touchVideoPixels ? 1 : 0]); // touch_coord_space
    body.add(_le16(1200));
    body.add(_le16(60));
    hello.add(body.toBytes());
    sock.send(hello.toBytes(), host, port);
  }

  void _onSocket(RawSocketEvent ev) {
    if (ev != RawSocketEvent.read) return;
    final sock = _sock!;
    final dg = sock.receive();
    if (dg == null) return;
    final data = dg.data;
    if (data.length < headerSize) return;
    final type = data[5];
    if (type == typeHelloHost) {
      final w = _readLe16(data, headerSize + 0);
      final h = _readLe16(data, headerSize + 2);
      final fmt = data[headerSize + 4];
      final log2 = data[headerSize + 5];
      if (fmt != 0) return; // only RGB565
      setState(() {
        _width = w;
        _height = h;
        _chunkPayloadLog2 = log2;
        _connected = true;
        _frameBuf = Uint8List(_width * _height * 2);
      });
      return;
    }
    if (type == typeVideoChunk) {
      final frameSeq = _readLe32(data, headerSize + 0);
      final chunkIndex = _readLe16(data, headerSize + 4);
      final chunksTotal = _readLe16(data, headerSize + 6);
      final width = _readLe16(data, headerSize + 8);
      final height = _readLe16(data, headerSize + 10);
      final payloadSize = _readLe16(data, headerSize + 14);
      final payloadOffset = headerSize + 16;
      if (width != _width || height != _height) return;

      if (_currentFrameSeq != frameSeq) {
        _currentFrameSeq = frameSeq;
        _expectChunks = chunksTotal;
        _gotChunks = 0;
      }
      final chunkPayload = data.sublist(payloadOffset, payloadOffset + payloadSize);
      final offset = chunkIndex * (1 << _chunkPayloadLog2);
      _frameBuf.setRange(offset, offset + payloadSize, chunkPayload);
      _gotChunks++;
      if (_gotChunks >= _expectChunks) {
        _assembleAndRender();
      }
    }
  }

  void _assembleAndRender() async {
    final rgba = _rgb565toRgba(_frameBuf, _width, _height);
    final c = Completer<ui.Image>();
    ui.decodeImageFromPixels(
      rgba,
      _width,
      _height,
      ui.PixelFormat.rgba8888,
      (img) => c.complete(img),
    );
    final img = await c.future;
    setState(() {
      _image = img;
    });
  }

  Uint8List _rgb565toRgba(Uint8List rgb, int w, int h) {
    final out = Uint8List(w * h * 4);
    int oi = 0;
    for (int i = 0; i < rgb.length; i += 2) {
      final lo = rgb[i];
      final hi = rgb[i + 1];
      final v = lo | (hi << 8);
      final r = ((v >> 11) & 0x1F) * 255 ~/ 31;
      final g = ((v >> 5) & 0x3F) * 255 ~/ 63;
      final b = (v & 0x1F) * 255 ~/ 31;
      out[oi++] = r;
      out[oi++] = g;
      out[oi++] = b;
      out[oi++] = 255;
    }
    return out;
  }

  List<int> _makeHeader(int type, int seq, int tsUs) {
    final b = BytesBuilder();
    // magic 'R3DS' little-endian: 0x52 0x33 0x44 0x53
    b.add([0x52, 0x33, 0x44, 0x53]);
    b.add([0x01]); // version
    b.add([type]);
    b.add([0x00, 0x00]); // flags
    b.add(_le32(seq));
    b.add(_le32(tsUs));
    return b.toBytes();
  }

  List<int> _le16(int v) => [v & 0xFF, (v >> 8) & 0xFF];
  List<int> _le32(int v) => [
        v & 0xFF,
        (v >> 8) & 0xFF,
        (v >> 16) & 0xFF,
        (v >> 24) & 0xFF,
      ];
  int _readLe16(Uint8List d, int off) => d[off] | (d[off + 1] << 8);
  int _readLe32(Uint8List d, int off) =>
      d[off] | (d[off + 1] << 8) | (d[off + 2] << 16) | (d[off + 3] << 24);

  void _sendTouch(int state, double localX, double localY, Size canvasSize) {
    if (_sock == null || _host == null) return;
    // Map local gesture to image coordinates (pixels of current frame)
    final scale = math.min(canvasSize.width / _width, canvasSize.height / _height);
    final dx = (canvasSize.width - _width * scale) / 2;
    final dy = (canvasSize.height - _height * scale) / 2;
    final imgX = ((localX - dx) / scale).clamp(0, _width - 1);
    final imgY = ((localY - dy) / scale).clamp(0, _height - 1);
    final int sendX = _touchVideoPixels
        ? imgX.round()
        : (imgX / _width * _logicalW).clamp(0, _logicalW - 1).round();
    final int sendY = _touchVideoPixels
        ? imgY.round()
        : (imgY / _height * _logicalH).clamp(0, _logicalH - 1).round();

    final pkt = BytesBuilder();
    pkt.add(_makeHeader(typeTouchEvent, 0, 0));
    pkt.add([state]);
    pkt.add(_le16(sendX));
    pkt.add(_le16(sendY));
    pkt.add([state == 2 ? 0 : 255]);
    _sock!.send(pkt.toBytes(), _host!, int.parse(_portController.text.trim()));
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: const Text('R3DS Client (iOS/Android)'),
      ),
      body: Column(
        children: [
          Padding(
            padding: const EdgeInsets.all(8),
            child: Row(
              children: [
                Expanded(
                  child: TextField(
                    controller: _ipController,
                    decoration: const InputDecoration(labelText: 'Host IP'),
                  ),
                ),
                const SizedBox(width: 8),
                SizedBox(
                  width: 100,
                  child: TextField(
                    controller: _portController,
                    decoration: const InputDecoration(labelText: 'Port'),
                  ),
                ),
                const SizedBox(width: 8),
                Row(children: [
                  Switch(
                    value: _touchVideoPixels,
                    onChanged: (v) => setState(() => _touchVideoPixels = v),
                  ),
                  const Text('Touch = video pixels'),
                ]),
                const SizedBox(width: 8),
                ElevatedButton(onPressed: _connect, child: const Text('Connect')),
              ],
            ),
          ),
          Expanded(
            child: LayoutBuilder(
              builder: (context, constraints) {
                final scale = math.min(
                    constraints.maxWidth / _width, constraints.maxHeight / _height);
                final canvasW = _width * scale;
                final canvasH = _height * scale;
                return Center(
                  child: GestureDetector(
                    onPanStart: (d) => _sendTouch(0, d.localPosition.dx, d.localPosition.dy,
                        Size(canvasW, canvasH)),
                    onPanUpdate: (d) => _sendTouch(1, d.localPosition.dx, d.localPosition.dy,
                        Size(canvasW, canvasH)),
                    onPanEnd: (_) => _sendTouch(2, -1, -1, Size(canvasW, canvasH)),
                    child: SizedBox(
                      width: canvasW,
                      height: canvasH,
                      child: CustomPaint(
                        painter: _image == null
                            ? _PlaceholderPainter()
                            : _ImagePainter(_image!),
                      ),
                    ),
                  ),
                );
              },
            ),
          ),
        ],
      ),
    );
  }
}

class _PlaceholderPainter extends CustomPainter {
  @override
  void paint(Canvas canvas, Size size) {
    final r = Rect.fromLTWH(0, 0, size.width, size.height);
    final p = Paint()..color = const Color(0xFF222244);
    canvas.drawRect(r, p);
    final tp = TextPainter(
      text: const TextSpan(text: 'Waiting...', style: TextStyle(color: Colors.white)),
      textDirection: TextDirection.ltr,
    )..layout();
    tp.paint(canvas, Offset((size.width - tp.width) / 2, (size.height - tp.height) / 2));
  }

  @override
  bool shouldRepaint(covariant CustomPainter oldDelegate) => false;
}

class _ImagePainter extends CustomPainter {
  final ui.Image image;
  _ImagePainter(this.image);

  @override
  void paint(Canvas canvas, Size size) {
    final paint = Paint();
    final src = Rect.fromLTWH(0, 0, image.width.toDouble(), image.height.toDouble());
    final scale = math.min(size.width / image.width, size.height / image.height);
    final dstW = image.width * scale;
    final dstH = image.height * scale;
    final dst = Rect.fromLTWH((size.width - dstW) / 2, (size.height - dstH) / 2, dstW, dstH);
    canvas.drawImageRect(image, src, dst, paint);
  }

  @override
  bool shouldRepaint(covariant _ImagePainter oldDelegate) => oldDelegate.image != image;
}

