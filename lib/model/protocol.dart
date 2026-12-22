import 'dart:typed_data';

/// Giao thức với firmware Escreen_Fish_App. Sửa ở đây thì phải sửa cả trong sketch.
abstract final class Uuids {
  static const service = '5b1e0001-7a3c-4c59-9d2e-0f15be0ca001';
  static const command = '5b1e0002-7a3c-4c59-9d2e-0f15be0ca001';
  static const state = '5b1e0003-7a3c-4c59-9d2e-0f15be0ca001';
  static const event = '5b1e0004-7a3c-4c59-9d2e-0f15be0ca001';
}

abstract final class Cmd {
  static Uint8List feed(double x, int count) =>
      Uint8List.fromList([1, (x * 255).round().clamp(0, 255), count.clamp(1, 10)]);

  static Uint8List remove(int id) => Uint8List.fromList([5, id & 0xFF, id >> 8]);

  static Uint8List glyphFish(int count) => Uint8List.fromList([6, count]);

  /// Cá vẽ tay dài hơn một gói Bluetooth nên phải chia nhỏ.
  static List<Uint8List> art(Uint8List data, {required int packetSize}) {
    final chunk = packetSize - 2;
    var sum = 0;
    for (final b in data) {
      sum = (sum * 31 + b) & 0xFFFF;
    }
    return [
      Uint8List.fromList([2, data.length & 0xFF, data.length >> 8]),
      for (var i = 0, seq = 0; i < data.length; i += chunk, seq++)
        Uint8List.fromList([3, seq & 0xFF, ...data.sublist(i, i + chunk > data.length ? data.length : i + chunk)]),
      Uint8List.fromList([4, sum & 0xFF, sum >> 8]),
    ];
  }
}

class TankFish {
  const TankFish(this.id, this.growth);
  final int id;

  /// 0..100
  final int growth;
}

class TankState {
  const TankState({this.glyphFish = 1, this.capacity = 6, this.fish = const []});

  final int glyphFish;
  final int capacity;
  final List<TankFish> fish;

  bool get isFull => fish.length >= capacity;

  static TankState? parse(Uint8List b) {
    if (b.length < 4 || b[0] != 1 || b.length < 4 + b[3] * 3) return null;
    return TankState(
      glyphFish: b[1],
      capacity: b[2],
      fish: [
        for (var i = 4; i < 4 + b[3] * 3; i += 3) TankFish(b[i] | (b[i + 1] << 8), b[i + 2]),
      ],
    );
  }
}
