// Cá vẽ tay và giao thức với firmware Escreen_Fish_App.
// Cùng quy ước với app Flutter: lib/model/fish_art.dart và lib/model/protocol.dart.
const Fish = (() => {
  const MAX_STROKES = 24, MAX_POINTS = 180;
  const clamp = (v, a, b) => Math.min(b, Math.max(a, v));

  function simplify(p, tolerance) {
    if (p.length < 3) return p.slice();
    const keep = new Set([0, p.length - 1]), stack = [[0, p.length - 1]];
    while (stack.length) {
      const [a, b] = stack.pop();
      const dx = p[b][0] - p[a][0], dy = p[b][1] - p[a][1], len2 = dx * dx + dy * dy;
      let best = tolerance, at = -1;
      for (let i = a + 1; i < b; i++) {
        const t = len2 ? clamp(((p[i][0] - p[a][0]) * dx + (p[i][1] - p[a][1]) * dy) / len2, 0, 1) : 0;
        const d = Math.hypot(p[i][0] - p[a][0] - t * dx, p[i][1] - p[a][1] - t * dy);
        if (d > best) { best = d; at = i; }
      }
      if (at > 0) { keep.add(at); stack.push([a, at], [at, b]); }
    }
    return p.filter((_, i) => keep.has(i));
  }

  // strokes: [{c: 0xRRGGBB, w, p: [[x, y], ...]}] theo pixel; đầu cá ở bên phải.
  function fromDrawing(id, drawing) {
    const src = drawing.slice(0, MAX_STROKES), all = src.flatMap(s => s.p);
    const xs = all.map(p => p[0]), ys = all.map(p => p[1]);
    const x0 = Math.min(...xs), x1 = Math.max(...xs), y0 = Math.min(...ys), y1 = Math.max(...ys);
    const k = Math.min(96 / Math.max(x1 - x0, 1), 64 / Math.max(y1 - y0, 1));
    const cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
    const fit = src.map(s => ({c: s.c, w: clamp(s.w * k, 1.6, 9), p: s.p.map(([x, y]) => [(x - cx) * k, (y - cy) * k])}));
    for (let tolerance = 0.35; ; tolerance *= 1.35) {
      const strokes = fit.map(s => ({...s, p: simplify(s.p, tolerance)}));
      if (strokes.reduce((n, s) => n + s.p.length, 0) <= MAX_POINTS) return {id, strokes};
    }
  }

  function encode(art) {
    const o = [1, art.id & 255, art.id >> 8, art.strokes.length], b = v => clamp(Math.round(v * 127 / 50), -127, 127) & 255;
    for (const s of art.strokes) {
      o.push(s.c >> 16 & 255, s.c >> 8 & 255, s.c & 255, clamp(Math.round(s.w * 10), 10, 255), s.p.length);
      for (const [x, y] of s.p) o.push(b(x), b(y));
    }
    return o;
  }

  // Gói 20 byte luôn lọt qua mọi kết nối Bluetooth LE.
  function packets(data, size = 20) {
    const out = [[2, data.length & 255, data.length >> 8]];
    let sum = 0;
    for (const v of data) sum = (sum * 31 + v) & 0xffff;
    for (let i = 0, seq = 0; i < data.length; i += size - 2, seq++) out.push([3, seq & 255, ...data.slice(i, i + size - 2)]);
    out.push([4, sum & 255, sum >> 8]);
    return out;
  }

  function parseState(b) {
    if (b.length < 4 || b[0] !== 1 || b.length < 4 + b[3] * 3) return null;
    const fish = [];
    for (let i = 4; i < 4 + b[3] * 3; i += 3) fish.push({id: b[i] | b[i + 1] << 8, growth: b[i + 2]});
    return {glyphs: b[1], capacity: b[2], fish};
  }

  return {
    MAX_STROKES, fromDrawing, encode, packets, parseState,
    feed: (x, n) => [1, clamp(Math.round(x * 255), 0, 255), clamp(n, 1, 10)],
    remove: id => [5, id & 255, id >> 8],
    glyphs: n => [6, n],
  };
})();
if (typeof module !== 'undefined') module.exports = Fish;
