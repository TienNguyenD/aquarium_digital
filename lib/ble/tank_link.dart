import 'dart:async';

import 'package:flutter/foundation.dart';
import 'package:universal_ble/universal_ble.dart';

import '../model/fish_art.dart';
import '../model/protocol.dart';

enum LinkStatus { offline, searching, connecting, ready }

/// Lỗi có câu chữ hiển thị được cho người dùng.
class TankException implements Exception {
  const TankException(this.message);
  final String message;
  @override
  String toString() => message;
}

/// Kết nối Bluetooth tới bể cá.
class TankLink extends ChangeNotifier {
  LinkStatus status = LinkStatus.offline;
  String? problem;
  TankState tank = const TankState();

  String? _device;
  int _packetSize = 20;
  bool _wanted = false;
  int _feedsInFlight = 0;
  StreamSubscription<bool>? _connectionSub;
  StreamSubscription<Uint8List>? _eventSub;
  Completer<void>? _artReply;

  bool get isReady => status == LinkStatus.ready;

  void _set(LinkStatus next, {String? problem}) {
    status = next;
    this.problem = problem;
    notifyListeners();
  }

  Future<void> connect() async {
    if (status != LinkStatus.offline) return;
    _wanted = true;
    _set(LinkStatus.searching);
    try {
      await UniversalBle.requestPermissions();
      if (await UniversalBle.getBluetoothAvailabilityState() == AvailabilityState.poweredOff) {
        throw const TankException('Bluetooth đang tắt. Bật lên rồi thử lại.');
      }
      final device = await _find();
      _set(LinkStatus.connecting);
      await _open(device.deviceId);
      _set(LinkStatus.ready);
    } on TankException catch (e) {
      await _drop();
      _set(LinkStatus.offline, problem: e.message);
    } catch (e) {
      debugPrint('Kết nối lỗi: $e');
      await _drop();
      _set(LinkStatus.offline, problem: 'Không kết nối được. Kiểm tra quyền Bluetooth và nguồn của bể.');
    }
  }

  Future<BleDevice> _find() async {
    final found = Completer<BleDevice>();
    final sub = UniversalBle.scanStream.listen((d) {
      if (!found.isCompleted) found.complete(d);
    });
    try {
      await UniversalBle.startScan(scanFilter: ScanFilter(withServices: [Uuids.service]));
      return await found.future.timeout(
        const Duration(seconds: 12),
        onTimeout: () => throw const TankException('Không thấy bể cá. Cắm nguồn cho bể và lại gần hơn.'),
      );
    } finally {
      await sub.cancel();
      await UniversalBle.stopScan();
    }
  }

  Future<void> _open(String id) async {
    _device = id;
    await UniversalBle.connect(id, timeout: const Duration(seconds: 12));
    _connectionSub = UniversalBle.connectionStream(id).listen((up) {
      if (!up) _lost();
    });
    try {
      final mtu = await UniversalBle.requestMtu(id, 247);
      _packetSize = (mtu - 3).clamp(20, 180);
    } catch (_) {
      _packetSize = 20;
    }
    await UniversalBle.discoverServices(id);
    _eventSub = UniversalBle.characteristicValueStream(id, Uuids.event).listen(_onEvent);
    await UniversalBle.subscribeNotifications(id, Uuids.service, Uuids.event);
    await _readState();
  }

  Future<void> _readState() async {
    final id = _device;
    if (id == null) return;
    final next = TankState.parse(await UniversalBle.read(id, Uuids.service, Uuids.state));
    if (next == null) return;
    tank = next;
    notifyListeners();
  }

  void _onEvent(Uint8List e) {
    if (e.length < 3) return;
    final reply = _artReply;
    switch (e[0]) {
      case 1:
        unawaited(_readState().catchError((Object err) => debugPrint('Đọc trạng thái lỗi: $err')));
      case 2:
        if (reply != null && !reply.isCompleted) reply.complete();
      case 3:
        if (reply != null && !reply.isCompleted) {
          reply.completeError(TankException(
            e[1] == 1 ? 'Bể đã đủ cá. Vớt bớt một con ở mục Trong bể.' : 'Bể nhận dữ liệu bị lỗi. Thử thả lại.',
          ));
        }
    }
  }

  void _lost() {
    if (_device == null) return;
    unawaited(_drop());
    _set(LinkStatus.offline, problem: 'Mất kết nối với bể.');
    if (_wanted) Timer(const Duration(seconds: 2), () => _wanted ? connect() : null);
  }

  Future<void> _drop() async {
    final id = _device;
    _device = null;
    final reply = _artReply;
    if (reply != null && !reply.isCompleted) reply.completeError(const TankException('Mất kết nối với bể.'));
    await _connectionSub?.cancel();
    await _eventSub?.cancel();
    _connectionSub = null;
    _eventSub = null;
    if (id != null) {
      try {
        await UniversalBle.disconnect(id);
      } catch (_) {
        // đã ngắt sẵn
      }
    }
  }

  Future<void> disconnect() async {
    _wanted = false;
    await _drop();
    _set(LinkStatus.offline);
  }

  Future<void> _write(Uint8List data, {bool fast = false}) {
    final id = _device;
    if (id == null || !isReady) throw const TankException('Chưa kết nối với bể.');
    return UniversalBle.write(id, Uuids.service, Uuids.command, data, withoutResponse: fast);
  }

  /// Thả đồ ăn. [x] là vị trí 0 (trái) đến 1 (phải) trong bể.
  Future<void> feed(double x, int count) async {
    if (!isReady || _feedsInFlight > 3) return; // đường truyền bận thì bỏ bớt hạt
    _feedsInFlight++;
    try {
      await _write(Cmd.feed(x, count), fast: true);
    } catch (e) {
      debugPrint('Thả đồ ăn lỗi: $e');
    } finally {
      _feedsInFlight--;
    }
  }

  Future<void> release(FishArt art) async {
    if (_artReply != null) throw const TankException('Đang thả một con cá khác.');
    final reply = _artReply = Completer<void>();
    // Lỗi có thể tới trước khi ta kịp chờ reply.
    unawaited(reply.future.catchError((Object _) {}));
    try {
      for (final packet in Cmd.art(art.encode(), packetSize: _packetSize)) {
        await _write(packet);
      }
      await reply.future.timeout(
        const Duration(seconds: 6),
        onTimeout: () => throw const TankException('Bể không trả lời. Thử thả lại.'),
      );
    } on TankException {
      rethrow;
    } catch (e) {
      debugPrint('Thả cá lỗi: $e');
      throw const TankException('Gửi cá không thành công. Thử lại.');
    } finally {
      _artReply = null;
    }
  }

  Future<void> remove(int id) => _write(Cmd.remove(id));

  Future<void> setGlyphFish(int count) => _write(Cmd.glyphFish(count));
}
