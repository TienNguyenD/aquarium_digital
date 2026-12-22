import 'dart:convert';
import 'dart:math';

import 'package:flutter/foundation.dart';
import 'package:shared_preferences/shared_preferences.dart';

import 'fish_art.dart';

/// Cá đã vẽ, lưu trên điện thoại.
class FishStore extends ChangeNotifier {
  static const _key = 'fish';
  final List<FishArt> fish = [];

  Future<void> load() async {
    final prefs = await SharedPreferences.getInstance();
    for (final raw in prefs.getStringList(_key) ?? const <String>[]) {
      try {
        fish.add(FishArt.fromJson(jsonDecode(raw) as Map<String, dynamic>));
      } catch (e) {
        debugPrint('Bỏ qua cá lưu bị hỏng: $e');
      }
    }
    notifyListeners();
  }

  int newId() {
    final random = Random();
    while (true) {
      final id = 1 + random.nextInt(0xFFFE);
      if (find(id) == null) return id;
    }
  }

  FishArt? find(int id) {
    for (final f in fish) {
      if (f.id == id) return f;
    }
    return null;
  }

  Future<void> add(FishArt art) {
    fish.insert(0, art);
    return _save();
  }

  Future<void> delete(int id) {
    fish.removeWhere((f) => f.id == id);
    return _save();
  }

  Future<void> _save() async {
    notifyListeners();
    final prefs = await SharedPreferences.getInstance();
    await prefs.setStringList(_key, [for (final f in fish) jsonEncode(f.toJson())]);
  }
}
