import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:flutter/scheduler.dart';

import '../model/fish_art.dart';

/// Vẽ các nét phát sáng giống màn hình của bể: màu sáng hơn thắng khi chồng nhau.
void paintStrokes(Canvas canvas, List<Stroke> strokes, Offset Function(Pt) place, double scale) {
  for (final s in strokes) {
    final paint = Paint()
      ..color = Color(0xFF000000 | s.color)
      ..blendMode = BlendMode.lighten
      ..style = PaintingStyle.stroke
      ..strokeCap = StrokeCap.round
      ..strokeJoin = StrokeJoin.round
      ..strokeWidth = s.width * scale;
    if (s.points.length == 1) {
      final o = place(s.points.first);
      canvas.drawLine(o, o + const Offset(0.1, 0), paint);
      continue;
    }
    final path = Path();
    for (final (i, p) in s.points.indexed) {
      final o = place(p);
      i == 0 ? path.moveTo(o.dx, o.dy) : path.lineTo(o.dx, o.dy);
    }
    canvas.drawPath(path, paint);
  }
}

class _FishPainter extends CustomPainter {
  _FishPainter(this.art, this.time, this.travel) : super(repaint: time);
  final FishArt art;
  final ValueNotifier<double> time;
  final bool travel;

  @override
  void paint(Canvas canvas, Size size) {
    canvas.clipRect(Offset.zero & size);
    final scale = travel ? size.height / 84 : math.min(size.width / 108, size.height / 76);
    final t = time.value;
    var cx = size.width / 2, facing = 1.0;
    if (travel) {
      final span = math.max(size.width / 2 - 54 * scale, 0.0);
      cx += span * math.sin(t * 0.7);
      facing = (math.cos(t * 0.7) * 5).clamp(-1.0, 1.0);
    }
    final phase = t * 6;
    // Cùng công thức uốn thân với hàm place() trong firmware.
    Offset place(Pt p) {
      final back = ((48 - p.x) / 96).clamp(0.0, 1.0);
      final amp = 0.8 + 4.2 * back * back;
      final angle = phase - back * 3.6;
      final wave = math.sin(angle) * amp, slope = -math.cos(angle) * amp * 0.045;
      return Offset(cx + (p.x - p.y * slope) * scale * facing, size.height / 2 + (p.y + wave) * scale);
    }

    paintStrokes(canvas, art.strokes, place, scale);
  }

  @override
  bool shouldRepaint(_FishPainter old) => old.art != art || old.travel != travel;
}

/// Cá đang bơi. [travel] cho cá bơi qua lại hết bề ngang.
class SwimmingFish extends StatefulWidget {
  const SwimmingFish(this.art, {super.key, this.travel = false});
  final FishArt art;
  final bool travel;

  @override
  State<SwimmingFish> createState() => _SwimmingFishState();
}

class _SwimmingFishState extends State<SwimmingFish> with SingleTickerProviderStateMixin {
  final _time = ValueNotifier<double>(0);
  late final Ticker _ticker = createTicker((t) => _time.value = t.inMicroseconds / 1e6);
  bool _still = false;

  @override
  void didChangeDependencies() {
    super.didChangeDependencies();
    _still = MediaQuery.disableAnimationsOf(context);
    if (_still) {
      _ticker.stop();
    } else if (!_ticker.isActive) {
      _ticker.start();
    }
  }

  @override
  void dispose() {
    _ticker.dispose();
    _time.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) => RepaintBoundary(
        child: CustomPaint(
          painter: _FishPainter(widget.art, _time, widget.travel && !_still),
          size: Size.infinite,
        ),
      );
}
