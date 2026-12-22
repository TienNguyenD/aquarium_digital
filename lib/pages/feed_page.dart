import 'dart:async';
import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:flutter/scheduler.dart';
import 'package:flutter/services.dart';
import 'package:sensors_plus/sensors_plus.dart';

import '../ble/tank_link.dart';
import '../ui/theme.dart';

class Grain {
  Grain(this.x, this.y, this.r, this.shade);
  double x, y, r, shade;
  double vx = 0, vy = 0;
}

/// Hũ đồ ăn: hạt lăn theo trọng lực thật của điện thoại, nghiêng đủ thì hạt rơi ra ngoài.
class Jar extends ChangeNotifier {
  static const capacity = 70;
  static const _gap = 0.045; // giây giữa hai hạt rơi ra

  final grains = <Grain>[];
  final _random = math.Random();
  Size size = Size.zero;
  double gx = 0, gy = 9.8; // trọng lực theo trục màn hình
  double _sinceExit = 0;

  bool get openTop => gy < -1.5;
  bool get openLeft => gx < -5;
  bool get openRight => gx > 5;
  bool get pouring => openTop || openLeft || openRight;

  void fill() {
    if (size.isEmpty) return;
    while (grains.length < capacity) {
      final r = 7 + _random.nextDouble() * 4;
      grains.add(Grain(
        r + _random.nextDouble() * (size.width - 2 * r),
        r + _random.nextDouble() * size.height * 0.5,
        r,
        _random.nextDouble(),
      ));
    }
  }

  /// Trả về vị trí 0..1 trong bể của các hạt vừa rơi ra.
  List<double> step(double dt) {
    final out = <double>[];
    if (size.isEmpty) return out;
    _sinceExit += dt;
    const sub = 2;
    final h = dt / sub;
    for (var n = 0; n < sub; n++) {
      for (final g in grains) {
        g.vx = (g.vx + gx * 170 * h) * 0.994;
        g.vy = (g.vy + gy * 170 * h) * 0.994;
        g.x += g.vx * h;
        g.y += g.vy * h;
      }
      _collide();
      grains.removeWhere((g) => _wall(g, out));
    }
    notifyListeners();
    return out;
  }

  void _collide() {
    for (var i = 0; i < grains.length; i++) {
      final a = grains[i];
      for (var j = i + 1; j < grains.length; j++) {
        final b = grains[j];
        final dx = b.x - a.x, dy = b.y - a.y, min = a.r + b.r, d2 = dx * dx + dy * dy;
        if (d2 >= min * min || d2 == 0) continue;
        final d = math.sqrt(d2), nx = dx / d, ny = dy / d, push = (min - d) / 2;
        a.x -= nx * push;
        a.y -= ny * push;
        b.x += nx * push;
        b.y += ny * push;
        final rel = (b.vx - a.vx) * nx + (b.vy - a.vy) * ny;
        if (rel < 0) {
          final k = rel * 0.6;
          a.vx += k * nx;
          a.vy += k * ny;
          b.vx -= k * nx;
          b.vy -= k * ny;
        }
      }
    }
  }

  /// true nếu hạt đã rơi ra khỏi hũ.
  bool _wall(Grain g, List<double> out) {
    final w = size.width, h = size.height;
    double? exit;
    if (g.y < g.r) {
      if (openTop) exit = g.x / w;
      g.y = g.r;
      g.vy = g.vy.abs() * 0.25;
    } else if (g.y > h - g.r) {
      g.y = h - g.r;
      g.vy = -g.vy.abs() * 0.25;
      g.vx *= 0.97;
    }
    if (g.x < g.r) {
      if (openLeft) exit = 0.22 + _random.nextDouble() * 0.16;
      g.x = g.r;
      g.vx = g.vx.abs() * 0.25;
    } else if (g.x > w - g.r) {
      if (openRight) exit = 0.62 + _random.nextDouble() * 0.16;
      g.x = w - g.r;
      g.vx = -g.vx.abs() * 0.25;
    }
    if (exit == null || _sinceExit < _gap) return false;
    _sinceExit = 0;
    out.add(exit.clamp(0.0, 1.0));
    return true;
  }
}

class FeedPage extends StatefulWidget {
  const FeedPage({super.key, required this.link, required this.active});
  final TankLink link;
  final bool active;

  @override
  State<FeedPage> createState() => _FeedPageState();
}

class _FeedPageState extends State<FeedPage> with SingleTickerProviderStateMixin {
  final _jar = Jar();
  final _pending = <double>[];
  late final Ticker _ticker = createTicker(_tick);
  StreamSubscription<AccelerometerEvent>? _sensor;
  bool _sensorMissing = false;
  Duration _last = Duration.zero;
  double _sinceSend = 0, _calm = 0;

  @override
  void initState() {
    super.initState();
    if (widget.active) _start();
  }

  @override
  void didUpdateWidget(FeedPage old) {
    super.didUpdateWidget(old);
    if (widget.active != old.active) widget.active ? _start() : _stop();
  }

  void _start() {
    _last = Duration.zero;
    if (!_ticker.isActive) _ticker.start();
    _sensor ??= accelerometerEventStream(samplingPeriod: SensorInterval.gameInterval).listen(
      (e) {
        // Cảm biến đo phản lực, nên cạnh phải chúc xuống thì e.x âm.
        _jar.gx += (-e.x - _jar.gx) * 0.35;
        _jar.gy += (e.y - _jar.gy) * 0.35;
      },
      onError: (Object _) => setState(() => _sensorMissing = true),
      cancelOnError: true,
    );
  }

  void _stop() {
    _ticker.stop();
    unawaited(_sensor?.cancel());
    _sensor = null;
  }

  void _tick(Duration now) {
    final dt = ((now - _last).inMicroseconds / 1e6).clamp(0.0, 0.033);
    _last = now;
    final out = _jar.step(dt);
    if (out.isNotEmpty) {
      _pending.addAll(out);
      unawaited(HapticFeedback.selectionClick());
    }
    _sinceSend += dt;
    if (_sinceSend > 0.12 && _pending.isNotEmpty) {
      _sinceSend = 0;
      final batch = _pending.take(8).toList();
      _pending.removeRange(0, batch.length);
      final x = batch.reduce((a, b) => a + b) / batch.length;
      unawaited(widget.link.feed(x, batch.length));
    }
    // Hết hạt và đã cầm thẳng lại thì tự đầy.
    _calm = _jar.pouring ? 0 : _calm + dt;
    if (_jar.grains.length < 6 && _calm > 0.8) _jar.fill();
  }

  void _pinch() {
    unawaited(HapticFeedback.lightImpact());
    unawaited(widget.link.feed(0.2 + math.Random().nextDouble() * 0.6, 4));
    if (!widget.link.isReady) say(context, 'Kết nối với bể trước đã nhé.');
  }

  @override
  void dispose() {
    _stop();
    _ticker.dispose();
    _jar.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final text = Theme.of(context).textTheme;
    return Column(
      children: [
        Expanded(
          child: LayoutBuilder(
            builder: (context, box) {
              final first = _jar.size.isEmpty;
              _jar.size = box.biggest;
              if (first) _jar.fill();
              return ClipRect(
                child: CustomPaint(
                  painter: _JarPainter(_jar),
                  size: box.biggest,
                  child: IgnorePointer(
                    child: Padding(
                      padding: const EdgeInsets.fromLTRB(24, 28, 24, 0),
                      child: Column(
                        children: [
                          Text('Nghiêng để cho ăn', style: text.headlineSmall),
                          const SizedBox(height: 6),
                          Text(
                            _sensorMissing
                                ? 'Máy này không có cảm biến nghiêng. Dùng nút bên dưới.'
                                : 'Dốc điện thoại sang trái, phải hoặc úp đầu máy xuống bể.',
                            textAlign: TextAlign.center,
                            style: text.bodyMedium?.copyWith(color: Tank.dim),
                          ),
                        ],
                      ),
                    ),
                  ),
                ),
              );
            },
          ),
        ),
        Padding(
          padding: const EdgeInsets.fromLTRB(20, 12, 20, 16),
          child: SizedBox(
            width: double.infinity,
            child: FilledButton.tonal(onPressed: _pinch, child: const Text('Thả một nhúm')),
          ),
        ),
      ],
    );
  }
}

class _JarPainter extends CustomPainter {
  _JarPainter(this.jar) : super(repaint: jar);
  final Jar jar;

  @override
  void paint(Canvas canvas, Size size) {
    final edge = Paint()
      ..color = Tank.food
      ..strokeWidth = 4;
    if (jar.openTop) canvas.drawLine(Offset.zero, Offset(size.width, 0), edge);
    if (jar.openLeft) canvas.drawLine(Offset.zero, Offset(0, size.height), edge);
    if (jar.openRight) canvas.drawLine(Offset(size.width, 0), Offset(size.width, size.height), edge);
    final fill = Paint(), shine = Paint()..color = const Color(0x66FFFFFF);
    for (final g in jar.grains) {
      fill.color = Color.lerp(const Color(0xFFE07A2C), Tank.food, g.shade)!;
      canvas.drawCircle(Offset(g.x, g.y), g.r, fill);
      canvas.drawCircle(Offset(g.x - g.r * 0.3, g.y - g.r * 0.35), g.r * 0.22, shine);
    }
  }

  @override
  bool shouldRepaint(_JarPainter old) => old.jar != jar;
}
