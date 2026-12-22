import 'dart:math' as math;
import 'dart:typed_data';

/// Một điểm trong hệ toạ độ của cá: thân dài từ -50 (đuôi) tới 50 (đầu).
class Pt {
  const Pt(this.x, this.y);
  final double x;
  final double y;
}

class Stroke {
  const Stroke(this.color, this.width, this.points);

  /// 0xRRGGBB
  final int color;
  final double width;
  final List<Pt> points;
}

/// Con cá người dùng vẽ. Đầu cá luôn ở phía x dương (bên phải).
class FishArt {
  FishArt(this.id, this.strokes);

  static const maxStrokes = 24;
  static const maxPoints = 180;
  static const _unit = 127 / 50;

  final int id;
  final List<Stroke> strokes;

  int get pointCount => strokes.fold(0, (n, s) => n + s.points.length);

  /// Chuyển nét vẽ trên màn hình (pixel) thành cá: canh giữa, thu về cỡ chuẩn
  /// và bớt điểm để mạch vẽ kịp.
  factory FishArt.fromDrawing(int id, List<Stroke> drawing) {
    final src = drawing.where((s) => s.points.isNotEmpty).take(maxStrokes).toList();
    if (src.isEmpty) throw ArgumentError('Chưa có nét vẽ nào');
    var minX = double.infinity, minY = double.infinity;
    var maxX = -double.infinity, maxY = -double.infinity;
    for (final p in src.expand((s) => s.points)) {
      minX = math.min(minX, p.x);
      maxX = math.max(maxX, p.x);
      minY = math.min(minY, p.y);
      maxY = math.max(maxY, p.y);
    }
    final scale = math.min(
      96 / math.max(maxX - minX, 1),
      64 / math.max(maxY - minY, 1),
    );
    final cx = (minX + maxX) / 2, cy = (minY + maxY) / 2;
    final fitted = [
      for (final s in src)
        Stroke(
          s.color,
          (s.width * scale).clamp(1.6, 9.0),
          [for (final p in s.points) Pt((p.x - cx) * scale, (p.y - cy) * scale)],
        ),
    ];
    var tolerance = 0.35;
    while (true) {
      final slim = [for (final s in fitted) Stroke(s.color, s.width, simplify(s.points, tolerance))];
      final art = FishArt(id, slim);
      if (art.pointCount <= maxPoints) return art;
      tolerance *= 1.35;
    }
  }

  /// Ramer–Douglas–Peucker.
  static List<Pt> simplify(List<Pt> pts, double tolerance) {
    if (pts.length < 3) return List.of(pts);
    final keep = List.filled(pts.length, false);
    keep[0] = keep[pts.length - 1] = true;
    final stack = [(0, pts.length - 1)];
    while (stack.isNotEmpty) {
      final (a, b) = stack.removeLast();
      var best = tolerance;
      var at = -1;
      for (var i = a + 1; i < b; i++) {
        final d = _distance(pts[i], pts[a], pts[b]);
        if (d > best) {
          best = d;
          at = i;
        }
      }
      if (at > 0) {
        keep[at] = true;
        stack
          ..add((a, at))
          ..add((at, b));
      }
    }
    return [
      for (var i = 0; i < pts.length; i++)
        if (keep[i]) pts[i],
    ];
  }

  static double _distance(Pt p, Pt a, Pt b) {
    final dx = b.x - a.x, dy = b.y - a.y;
    final len2 = dx * dx + dy * dy;
    final t = len2 == 0 ? 0.0 : (((p.x - a.x) * dx + (p.y - a.y) * dy) / len2).clamp(0.0, 1.0);
    final ex = p.x - a.x - t * dx, ey = p.y - a.y - t * dy;
    return math.sqrt(ex * ex + ey * ey);
  }

  /// Dữ liệu gửi cho mạch, khớp với validArt() trong firmware.
  Uint8List encode() {
    final out = BytesBuilder();
    out.add([1, id & 0xFF, id >> 8, strokes.length]);
    for (final s in strokes) {
      out.add([
        (s.color >> 16) & 0xFF,
        (s.color >> 8) & 0xFF,
        s.color & 0xFF,
        (s.width * 10).round().clamp(10, 255),
        s.points.length,
      ]);
      for (final p in s.points) {
        out.add([_byte(p.x), _byte(p.y)]);
      }
    }
    return out.toBytes();
  }

  static int _byte(double v) => (v * _unit).round().clamp(-127, 127) & 0xFF;

  Map<String, Object> toJson() => {
        'id': id,
        'strokes': [
          for (final s in strokes)
            {
              'c': s.color,
              'w': s.width,
              'p': [
                for (final p in s.points) ...[p.x, p.y],
              ],
            },
        ],
      };

  factory FishArt.fromJson(Map<String, dynamic> json) => FishArt(
        json['id'] as int,
        [
          for (final raw in json['strokes'] as List<dynamic>)
            _strokeFromJson(raw as Map<String, dynamic>),
        ],
      );

  static Stroke _strokeFromJson(Map<String, dynamic> json) {
    final p = [for (final v in json['p'] as List<dynamic>) (v as num).toDouble()];
    return Stroke(
      json['c'] as int,
      (json['w'] as num).toDouble(),
      [for (var i = 0; i + 1 < p.length; i += 2) Pt(p[i], p[i + 1])],
    );
  }
}
