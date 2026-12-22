import 'package:flutter/material.dart';

abstract final class Tank {
  static const black = Color(0xFF04070B);
  static const panel = Color(0xFF0D151D);
  static const edge = Color(0xFF223240);
  static const text = Color(0xFFE4F1F7);
  static const dim = Color(0xFF8AA3B2);
  static const water = Color(0xFF46C8FF);
  static const weed = Color(0xFF28EB96);
  static const food = Color(0xFFFFBE46);
}

/// Màu bút vẽ: đều là màu sáng vì nền đen trong khối kính là trong suốt.
const inks = <int>[0x46C8FF, 0x28EB96, 0xFFBE46, 0xFF7A3C, 0xFF5AA0, 0xBE82FF, 0xF4F8FA, 0x3C64FF];

ThemeData tankTheme() {
  final scheme = ColorScheme.fromSeed(seedColor: Tank.water, brightness: Brightness.dark).copyWith(
    primary: Tank.water,
    onPrimary: Tank.black,
    surface: Tank.black,
    onSurface: Tank.text,
    onSurfaceVariant: Tank.dim,
    outline: Tank.edge,
  );
  return ThemeData(
    colorScheme: scheme,
    scaffoldBackgroundColor: Tank.black,
    navigationBarTheme: const NavigationBarThemeData(backgroundColor: Tank.panel, height: 68),
    snackBarTheme: const SnackBarThemeData(
      behavior: SnackBarBehavior.floating,
      backgroundColor: Tank.panel,
      contentTextStyle: TextStyle(color: Tank.text),
    ),
    filledButtonTheme: FilledButtonThemeData(
      style: FilledButton.styleFrom(minimumSize: const Size(64, 50)),
    ),
  );
}

void say(BuildContext context, String message) {
  ScaffoldMessenger.of(context)
    ..hideCurrentSnackBar()
    ..showSnackBar(SnackBar(content: Text(message)));
}
