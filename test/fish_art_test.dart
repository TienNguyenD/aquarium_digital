import 'dart:math' as math;

import 'package:be_ca/model/fish_art.dart';
import 'package:be_ca/model/protocol.dart';
import 'package:flutter_test/flutter_test.dart';

void main() {
  List<Stroke> scribble(int strokes, int points) => [
        for (var s = 0; s < strokes; s++)
          Stroke(0x46C8FF, 8, [
            for (var i = 0; i < points; i++) Pt(40 + i * 2.0, 100 + 40 * math.sin(i * 0.4 + s) + s * 3),
          ]),
      ];

  test('cá vẽ rậm vẫn nằm trong giới hạn của mạch', () {
    final art = FishArt.fromDrawing(300, scribble(24, 150));
    expect(art.pointCount, lessThanOrEqualTo(FishArt.maxPoints));
    expect(art.encode().length, lessThanOrEqualTo(488));
  });

  test('chia gói rồi ghép lại đúng dữ liệu', () {
    final data = FishArt.fromDrawing(300, scribble(6, 60)).encode();
    for (final size in [20, 180]) {
      final packets = Cmd.art(data, packetSize: size);
      expect(packets.every((p) => p.length <= size), isTrue);
      final joined = [for (final p in packets.skip(1).take(packets.length - 2)) ...p.skip(2)];
      expect(joined, data);
    }
  });

  test('lưu và đọc lại cá', () {
    final art = FishArt.fromDrawing(7, scribble(3, 40));
    expect(FishArt.fromJson(art.toJson()).encode(), art.encode());
  });
}
