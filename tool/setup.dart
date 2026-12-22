// Chạy một lần: dart run tool/setup.dart
// Tạo thư mục android/ios/macos rồi thêm quyền Bluetooth và cảm biến.
import 'dart:io';

const _bluetooth = 'Ứng dụng dùng Bluetooth để cho cá ăn và thả cá vào bể.';
const _motion = 'Ứng dụng đọc độ nghiêng của điện thoại để đổ đồ ăn cho cá.';

const _androidPermissions = '''
    <uses-permission android:name="android.permission.BLUETOOTH_SCAN" android:usesPermissionFlags="neverForLocation" />
    <uses-permission android:name="android.permission.BLUETOOTH_CONNECT" />
    <uses-permission android:name="android.permission.BLUETOOTH" android:maxSdkVersion="30" />
    <uses-permission android:name="android.permission.BLUETOOTH_ADMIN" android:maxSdkVersion="30" />
    <uses-permission android:name="android.permission.ACCESS_COARSE_LOCATION" android:maxSdkVersion="28" />
    <uses-permission android:name="android.permission.ACCESS_FINE_LOCATION" android:maxSdkVersion="30" />
''';

Future<void> main(List<String> args) async {
  if (!File('pubspec.yaml').existsSync()) {
    stderr.writeln('Hãy chạy lệnh này trong thư mục be_ca.');
    exitCode = 1;
    return;
  }
  if (!args.contains('--patch-only')) {
    await _flutter(['create', '--platforms=android,ios,macos', '--org', 'vn.beca', '--project-name', 'be_ca', '.']);
    // Bài test mẫu của Flutter không hợp với app này.
    final sample = File('test/widget_test.dart');
    if (sample.existsSync()) sample.deleteSync();
  }

  _patch('android/app/src/main/AndroidManifest.xml', 'BLUETOOTH_SCAN', (s) {
    final at = s.indexOf(RegExp(r'[ \t]*<application'));
    return s
        .replaceRange(at, at, _androidPermissions)
        .replaceFirst(RegExp('android:label="[^"]*"'), 'android:label="Bể Cá"');
  });
  _patch('ios/Runner/Info.plist', 'NSBluetoothAlwaysUsageDescription', (s) => _plist(s, {
        'NSBluetoothAlwaysUsageDescription': _bluetooth,
        'NSMotionUsageDescription': _motion,
      }));
  _patch('macos/Runner/Info.plist', 'NSBluetoothAlwaysUsageDescription',
      (s) => _plist(s, {'NSBluetoothAlwaysUsageDescription': _bluetooth}));
  for (final f in ['DebugProfile', 'Release']) {
    _patch('macos/Runner/$f.entitlements', 'device.bluetooth', (s) {
      final at = s.lastIndexOf('</dict>');
      return s.replaceRange(at, at, '\t<key>com.apple.security.device.bluetooth</key>\n\t<true/>\n');
    });
  }

  if (!args.contains('--patch-only')) await _flutter(['pub', 'get']);
  stdout.writeln('\nXong. Cắm điện thoại rồi chạy: flutter run');
}

String _plist(String s, Map<String, String> keys) {
  final at = s.lastIndexOf('</dict>');
  final add = [for (final e in keys.entries) '\t<key>${e.key}</key>\n\t<string>${e.value}</string>\n'].join();
  return s.replaceRange(at, at, add);
}

void _patch(String path, String marker, String Function(String) edit) {
  final file = File(path);
  if (!file.existsSync()) {
    stdout.writeln('Bỏ qua $path (không có).');
    return;
  }
  final text = file.readAsStringSync();
  if (text.contains(marker)) return; // đã thêm từ lần trước
  file.writeAsStringSync(edit(text));
  stdout.writeln('Đã thêm quyền vào $path');
}

Future<void> _flutter(List<String> args) async {
  final p = await Process.start('flutter', args, runInShell: true, mode: ProcessStartMode.inheritStdio);
  final code = await p.exitCode;
  if (code != 0) {
    stderr.writeln('Lệnh "flutter ${args.join(' ')}" bị lỗi.');
    exit(code);
  }
}
