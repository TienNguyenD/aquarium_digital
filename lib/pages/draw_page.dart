import 'package:flutter/material.dart';

import '../ble/tank_link.dart';
import '../model/fish_art.dart';
import '../model/fish_store.dart';
import '../ui/fish_view.dart';
import '../ui/theme.dart';

class DrawPage extends StatefulWidget {
  const DrawPage({super.key, required this.link, required this.store});
  final TankLink link;
  final FishStore store;

  @override
  State<DrawPage> createState() => _DrawPageState();
}

class _DrawPageState extends State<DrawPage> {
  static const _widths = [4.0, 8.0, 15.0];

  final _strokes = <Stroke>[];
  FishArt? _preview;
  int _ink = inks.first;
  double _width = _widths[1];
  int? _pointer; // chỉ theo một ngón
  bool _sending = false;

  void _down(PointerDownEvent e) {
    if (_pointer != null || _sending) return;
    if (_strokes.length >= FishArt.maxStrokes) {
      say(context, 'Tối đa ${FishArt.maxStrokes} nét. Hoàn tác bớt để vẽ tiếp.');
      return;
    }
    _pointer = e.pointer;
    setState(() => _strokes.add(Stroke(_ink, _width, [Pt(e.localPosition.dx, e.localPosition.dy)])));
  }

  void _move(PointerMoveEvent e, Size size) {
    if (e.pointer != _pointer) return;
    final p = Pt(e.localPosition.dx.clamp(0, size.width), e.localPosition.dy.clamp(0, size.height));
    final last = _strokes.last.points.last;
    if ((p.x - last.x).abs() + (p.y - last.y).abs() < 2) return;
    setState(() => _strokes.last.points.add(p));
  }

  void _up(PointerEvent e) {
    if (e.pointer != _pointer) return;
    _pointer = null;
    _refresh();
  }

  void _refresh() => setState(() => _preview = _strokes.isEmpty ? null : FishArt.fromDrawing(1, _strokes));

  void _undo() {
    _strokes.removeLast();
    _refresh();
  }

  void _clear() {
    _strokes.clear();
    _refresh();
  }

  Future<void> _release() async {
    setState(() => _sending = true);
    final art = FishArt.fromDrawing(widget.store.newId(), _strokes);
    try {
      await widget.link.release(art);
      await widget.store.add(art);
      if (!mounted) return;
      _clear();
      say(context, 'Cá đã vào bể. Cho ăn để cá lớn nhé!');
    } on TankException catch (e) {
      if (mounted) say(context, e.message);
    } finally {
      if (mounted) setState(() => _sending = false);
    }
  }

  @override
  Widget build(BuildContext context) {
    final ready = widget.link.isReady;
    final hasFish = _strokes.isNotEmpty;
    return Padding(
      padding: const EdgeInsets.fromLTRB(16, 8, 16, 16),
      child: Column(
        children: [
          Expanded(
            child: LayoutBuilder(
              builder: (context, box) => Listener(
                onPointerDown: _down,
                onPointerMove: (e) => _move(e, box.biggest),
                onPointerUp: _up,
                onPointerCancel: _up,
                child: Container(
                  decoration: BoxDecoration(
                    color: Colors.black,
                    border: Border.all(color: Tank.edge),
                    borderRadius: BorderRadius.circular(16),
                  ),
                  clipBehavior: Clip.antiAlias,
                  child: CustomPaint(
                    size: Size.infinite,
                    painter: _CanvasPainter(_strokes, showGuide: !hasFish),
                    child: hasFish
                        ? null
                        : const Center(
                            child: Padding(
                              padding: EdgeInsets.only(top: 150),
                              child: Text('Vẽ cá quay đầu sang phải', style: TextStyle(color: Tank.dim)),
                            ),
                          ),
                  ),
                ),
              ),
            ),
          ),
          const SizedBox(height: 10),
          SizedBox(
            height: 64,
            child: _preview == null
                ? const Center(child: Text('Cá sẽ bơi thử ở đây', style: TextStyle(color: Tank.dim)))
                : SwimmingFish(_preview!, travel: true),
          ),
          const SizedBox(height: 6),
          Row(
            children: [
              for (final c in inks)
                Expanded(
                  child: _Swatch(color: c, selected: c == _ink, onTap: () => setState(() => _ink = c)),
                ),
            ],
          ),
          Row(
            children: [
              for (final (i, w) in _widths.indexed)
                Semantics(
                  label: ['Nét mảnh', 'Nét vừa', 'Nét đậm'][i],
                  button: true,
                  selected: w == _width,
                  child: InkResponse(
                    onTap: () => setState(() => _width = w),
                    child: SizedBox(
                      width: 48,
                      height: 48,
                      child: Center(
                        child: Container(
                          width: w + 5,
                          height: w + 5,
                          decoration: BoxDecoration(
                            shape: BoxShape.circle,
                            color: w == _width ? Color(0xFF000000 | _ink) : Tank.edge,
                          ),
                        ),
                      ),
                    ),
                  ),
                ),
              const Spacer(),
              IconButton(onPressed: hasFish && !_sending ? _undo : null, icon: const Icon(Icons.undo), tooltip: 'Hoàn tác'),
              IconButton(
                onPressed: hasFish && !_sending ? _clear : null,
                icon: const Icon(Icons.delete_outline),
                tooltip: 'Xoá hết',
              ),
            ],
          ),
          const SizedBox(height: 6),
          SizedBox(
            width: double.infinity,
            child: FilledButton(
              onPressed: hasFish && ready && !_sending ? _release : null,
              child: Text(_sending ? 'Đang thả…' : (ready ? 'Thả vào bể' : 'Kết nối để thả vào bể')),
            ),
          ),
        ],
      ),
    );
  }
}

class _Swatch extends StatelessWidget {
  const _Swatch({required this.color, required this.selected, required this.onTap});
  final int color;
  final bool selected;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) => Semantics(
        label: 'Màu ${inks.indexOf(color) + 1}',
        button: true,
        selected: selected,
        child: InkResponse(
          onTap: onTap,
          child: SizedBox(
            height: 48,
            child: Center(
              child: Container(
                width: 32,
                height: 32,
                decoration: BoxDecoration(
                  shape: BoxShape.circle,
                  color: Color(0xFF000000 | color),
                  border: Border.all(
                    color: selected ? Tank.text : Colors.transparent,
                    width: 3,
                    strokeAlign: BorderSide.strokeAlignOutside,
                  ),
                ),
              ),
            ),
          ),
        ),
      );
}

class _CanvasPainter extends CustomPainter {
  _CanvasPainter(this.strokes, {required this.showGuide});
  final List<Stroke> strokes;
  final bool showGuide;

  @override
  void paint(Canvas canvas, Size size) {
    if (showGuide) _guide(canvas, size);
    paintStrokes(canvas, strokes, (p) => Offset(p.x, p.y), 1);
  }

  void _guide(Canvas canvas, Size size) {
    final paint = Paint()
      ..color = Tank.edge
      ..style = PaintingStyle.stroke
      ..strokeWidth = 2;
    final c = size.center(Offset.zero), w = size.width * 0.27, h = w * 0.5;
    canvas.drawOval(Rect.fromCenter(center: c, width: w * 2, height: h * 2), paint);
    canvas.drawPath(
      Path()
        ..moveTo(c.dx - w, c.dy)
        ..lineTo(c.dx - w * 1.5, c.dy - h * 0.7)
        ..lineTo(c.dx - w * 1.5, c.dy + h * 0.7)
        ..close(),
      paint,
    );
    canvas.drawCircle(c + Offset(w * 0.6, -h * 0.2), 4, paint);
  }

  @override
  bool shouldRepaint(_CanvasPainter old) => true;
}
