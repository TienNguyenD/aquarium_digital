import 'package:flutter/material.dart';

import '../ble/tank_link.dart';
import '../model/fish_store.dart';
import '../model/protocol.dart';
import '../ui/fish_view.dart';
import '../ui/theme.dart';

class TankPage extends StatelessWidget {
  const TankPage({super.key, required this.link, required this.store});
  final TankLink link;
  final FishStore store;

  Future<void> _try(BuildContext context, Future<void> Function() action) async {
    try {
      await action();
    } on TankException catch (e) {
      if (context.mounted) say(context, e.message);
    } catch (_) {
      if (context.mounted) say(context, 'Bể không nhận lệnh. Thử lại.');
    }
  }

  @override
  Widget build(BuildContext context) {
    final text = Theme.of(context).textTheme;
    final tank = link.tank;
    final inTank = {if (link.isReady) for (final f in tank.fish) f.id};
    final resting = [
      for (final f in store.fish)
        if (!inTank.contains(f.id)) f,
    ];
    return ListView(
      padding: const EdgeInsets.fromLTRB(20, 16, 20, 24),
      children: [
        if (link.isReady) ...[
          Text('Cá ký tự <o)))><', style: text.titleMedium),
          const SizedBox(height: 10),
          SegmentedButton<int>(
            segments: [for (var i = 0; i <= 3; i++) ButtonSegment(value: i, label: Text('$i'))],
            selected: {tank.glyphFish.clamp(0, 3)},
            showSelectedIcon: false,
            onSelectionChanged: (s) => _try(context, () => link.setGlyphFish(s.first)),
          ),
          const SizedBox(height: 28),
          Text('Cá bạn vẽ: ${tank.fish.length}/${tank.capacity}', style: text.titleMedium),
          const SizedBox(height: 4),
          if (tank.fish.isEmpty)
            Padding(
              padding: const EdgeInsets.symmetric(vertical: 12),
              child: Text('Chưa có con nào. Sang mục Vẽ cá để thả con đầu tiên.', style: text.bodyMedium?.copyWith(color: Tank.dim)),
            ),
          for (final f in tank.fish) _inTank(context, f),
        ] else
          Padding(
            padding: const EdgeInsets.only(bottom: 8),
            child: Text('Kết nối với bể để xem cá đang nuôi.', style: text.bodyLarge?.copyWith(color: Tank.dim)),
          ),
        if (resting.isNotEmpty) ...[
          const SizedBox(height: 28),
          Text('Đã vẽ, chưa ở trong bể', style: text.titleMedium),
          const SizedBox(height: 4),
          for (final f in resting)
            _Row(
              picture: SwimmingFish(f),
              label: const SizedBox.shrink(),
              actions: [
                TextButton(
                  onPressed: link.isReady ? () => _try(context, () => link.release(f)) : null,
                  child: const Text('Thả lại'),
                ),
                IconButton(
                  onPressed: () => _confirmDelete(context, f.id),
                  icon: const Icon(Icons.delete_outline),
                  tooltip: 'Xoá bản vẽ',
                ),
              ],
            ),
        ],
      ],
    );
  }

  Widget _inTank(BuildContext context, TankFish f) {
    final art = store.find(f.id);
    return _Row(
      picture: art == null ? const Icon(Icons.set_meal_outlined, color: Tank.dim) : SwimmingFish(art),
      label: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Text(f.growth >= 100 ? 'Đã lớn hết cỡ' : 'Lớn ${f.growth}%'),
          const SizedBox(height: 6),
          LinearProgressIndicator(
            value: f.growth / 100,
            color: Tank.weed,
            backgroundColor: Tank.edge,
            borderRadius: BorderRadius.circular(4),
          ),
        ],
      ),
      actions: [
        TextButton(onPressed: () => _try(context, () => link.remove(f.id)), child: const Text('Vớt ra')),
      ],
    );
  }

  Future<void> _confirmDelete(BuildContext context, int id) async {
    final yes = await showDialog<bool>(
      context: context,
      builder: (context) => AlertDialog(
        title: const Text('Xoá bản vẽ này?'),
        content: const Text('Không lấy lại được sau khi xoá.'),
        actions: [
          TextButton(onPressed: () => Navigator.pop(context, false), child: const Text('Giữ lại')),
          TextButton(onPressed: () => Navigator.pop(context, true), child: const Text('Xoá')),
        ],
      ),
    );
    if (yes ?? false) await store.delete(id);
  }
}

class _Row extends StatelessWidget {
  const _Row({required this.picture, required this.label, required this.actions});
  final Widget picture;
  final Widget label;
  final List<Widget> actions;

  @override
  Widget build(BuildContext context) => Padding(
        padding: const EdgeInsets.symmetric(vertical: 8),
        child: Row(
          children: [
            SizedBox(width: 104, height: 68, child: picture),
            const SizedBox(width: 14),
            Expanded(child: label),
            const SizedBox(width: 6),
            ...actions,
          ],
        ),
      );
}
