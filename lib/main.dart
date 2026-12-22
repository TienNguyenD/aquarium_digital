import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import 'ble/tank_link.dart';
import 'model/fish_store.dart';
import 'pages/draw_page.dart';
import 'pages/feed_page.dart';
import 'pages/tank_page.dart';
import 'ui/theme.dart';

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  // Khoá hướng dọc để màn hình không xoay khi đang dốc đồ ăn.
  await SystemChrome.setPreferredOrientations([DeviceOrientation.portraitUp]);
  final store = FishStore();
  await store.load();
  runApp(FishTankApp(link: TankLink(), store: store));
}

class FishTankApp extends StatelessWidget {
  const FishTankApp({super.key, required this.link, required this.store});
  final TankLink link;
  final FishStore store;

  @override
  Widget build(BuildContext context) => MaterialApp(
        title: 'Bể Cá',
        debugShowCheckedModeBanner: false,
        theme: tankTheme(),
        home: Home(link: link, store: store),
      );
}

class Home extends StatefulWidget {
  const Home({super.key, required this.link, required this.store});
  final TankLink link;
  final FishStore store;

  @override
  State<Home> createState() => _HomeState();
}

class _HomeState extends State<Home> {
  int _tab = 0;

  @override
  void initState() {
    super.initState();
    unawaited(widget.link.connect());
  }

  @override
  Widget build(BuildContext context) => ListenableBuilder(
        listenable: Listenable.merge([widget.link, widget.store]),
        builder: (context, _) => Scaffold(
          body: SafeArea(
            child: Column(
              children: [
                _LinkBar(widget.link),
                Expanded(
                  child: IndexedStack(
                    index: _tab,
                    children: [
                      FeedPage(link: widget.link, active: _tab == 0),
                      TickerMode(enabled: _tab == 1, child: DrawPage(link: widget.link, store: widget.store)),
                      TickerMode(enabled: _tab == 2, child: TankPage(link: widget.link, store: widget.store)),
                    ],
                  ),
                ),
              ],
            ),
          ),
          bottomNavigationBar: NavigationBar(
            selectedIndex: _tab,
            onDestinationSelected: (i) => setState(() => _tab = i),
            destinations: const [
              NavigationDestination(icon: Icon(Icons.grain), label: 'Cho ăn'),
              NavigationDestination(icon: Icon(Icons.draw_outlined), label: 'Vẽ cá'),
              NavigationDestination(icon: Icon(Icons.water), label: 'Trong bể'),
            ],
          ),
        ),
      );
}

class _LinkBar extends StatelessWidget {
  const _LinkBar(this.link);
  final TankLink link;

  @override
  Widget build(BuildContext context) {
    final (label, color) = switch (link.status) {
      LinkStatus.offline => (link.problem ?? 'Chưa kết nối với bể', Tank.food),
      LinkStatus.searching => ('Đang tìm bể…', Tank.dim),
      LinkStatus.connecting => ('Đang kết nối…', Tank.dim),
      LinkStatus.ready => ('Đã kết nối với bể', Tank.weed),
    };
    return Padding(
      padding: const EdgeInsets.fromLTRB(20, 6, 12, 6),
      child: ConstrainedBox(
        constraints: const BoxConstraints(minHeight: 48),
        child: Row(
          children: [
            Container(width: 9, height: 9, decoration: BoxDecoration(color: color, shape: BoxShape.circle)),
            const SizedBox(width: 12),
            Expanded(child: Text(label)),
            if (link.status == LinkStatus.offline) TextButton(onPressed: link.connect, child: const Text('Kết nối')),
            if (link.isReady) TextButton(onPressed: link.disconnect, child: const Text('Ngắt')),
          ],
        ),
      ),
    );
  }
}
