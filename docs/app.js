'use strict';
const $ = id => document.getElementById(id);
const INKS = [0x46C8FF, 0x28EB96, 0xFFBE46, 0xFF7A3C, 0xFF5AA0, 0xBE82FF, 0xF4F8FA, 0x3C64FF];
const css = c => '#' + c.toString(16).padStart(6, '0');
const isApple = /iPhone|iPad|iPod/.test(navigator.userAgent) || (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1);
let sayTimer;
function say(text) {
  $('say').textContent = text;
  $('say').classList.add('on');
  clearTimeout(sayTimer);
  sayTimer = setTimeout(() => $('say').classList.remove('on'), 4000);
}
class Told extends Error {} // lỗi có câu chữ cho người dùng

// ---------- Bluetooth ----------
const uuid = n => `5b1e000${n}-7a3c-4c59-9d2e-0f15be0ca001`;
const link = {
  status: 'off', device: null, cmd: null, state: null, tank: {glyphs: 1, capacity: 6, fish: []},
  queue: Promise.resolve(), waiting: 0, reply: null, wanted: false,
  get ready() { return this.status === 'ready'; },
  // Trình duyệt chỉ cho một thao tác GATT mỗi lúc.
  run(job) {
    this.waiting++;
    const p = this.queue.then(job).finally(() => this.waiting--);
    this.queue = p.catch(() => {});
    return p;
  },
  set(status, text) { this.status = status; $('status').textContent = text; paintLink(); },
  async connect() {
    if (!navigator.bluetooth) {
      say(isApple ? 'Safari trên iPhone không hỗ trợ Bluetooth cho web. Mở trang này bằng ứng dụng Bluefy.' : 'Trình duyệt này không hỗ trợ Bluetooth. Hãy dùng Chrome trên Android.');
      return;
    }
    let device;
    try {
      device = await navigator.bluetooth.requestDevice({filters: [{services: [uuid(1)]}]});
    } catch (e) {
      if (e.name !== 'NotFoundError') say('Không mở được Bluetooth. Kiểm tra Bluetooth và quyền của trình duyệt.');
      return; // người dùng đóng bảng chọn
    }
    if (this.device !== device) {
      this.device = device;
      device.addEventListener('gattserverdisconnected', () => this.lost());
    }
    this.wanted = true;
    await this.open();
  },
  async open() {
    this.set('busy', 'Đang kết nối…');
    try {
      const service = await (await this.device.gatt.connect()).getPrimaryService(uuid(1));
      this.cmd = await service.getCharacteristic(uuid(2));
      this.state = await service.getCharacteristic(uuid(3));
      const events = await service.getCharacteristic(uuid(4));
      events.oncharacteristicvaluechanged = e => this.event(e.target.value);
      await events.startNotifications();
      await this.refresh();
      this.set('ready', 'Đã kết nối với bể');
      return true;
    } catch (e) {
      console.warn(e);
      this.set('off', 'Không kết nối được với bể');
      return false;
    }
  },
  async refresh() {
    const v = await this.run(() => this.state.readValue());
    this.tank = Fish.parseState(new Uint8Array(v.buffer, v.byteOffset, v.byteLength)) || this.tank;
    paintTank();
  },
  event(v) {
    const kind = v.getUint8(0), a = v.getUint8(1);
    if (kind === 1) this.refresh().catch(console.warn);
    if (kind === 2) this.reply?.resolve();
    if (kind === 3) this.reply?.reject(new Told(a === 1 ? 'Bể đã đủ cá. Vớt bớt một con ở mục Trong bể.' : 'Bể nhận dữ liệu bị lỗi. Thử thả lại.'));
  },
  async lost() {
    this.reply?.reject(new Told('Mất kết nối với bể.'));
    if (this.status !== 'ready') return;
    this.set('off', 'Mất kết nối với bể');
    for (let i = 0; this.wanted && i < 3; i++) {
      await new Promise(r => setTimeout(r, 2000));
      if (!this.wanted || await this.open()) return;
    }
  },
  disconnect() {
    this.wanted = false;
    this.set('off', 'Chưa kết nối với bể');
    this.device?.gatt.disconnect();
  },
  send(bytes, fast) {
    if (!this.ready) return Promise.reject(new Told('Chưa kết nối với bể.'));
    const data = new Uint8Array(bytes);
    return this.run(() => fast ? this.cmd.writeValueWithoutResponse(data) : this.cmd.writeValueWithResponse(data));
  },
  feed(x, n) {
    if (this.ready && this.waiting < 4) this.send(Fish.feed(x, n), true).catch(console.warn);
  },
  async release(art) {
    if (this.reply) throw new Told('Đang thả một con cá khác.');
    let timer;
    const answered = new Promise((resolve, reject) => { this.reply = {resolve, reject}; });
    answered.catch(() => {});
    try {
      for (const p of Fish.packets(Fish.encode(art))) await this.send(p);
      timer = setTimeout(() => this.reply?.reject(new Told('Bể không trả lời. Thử thả lại.')), 6000);
      await answered;
    } catch (e) {
      throw e instanceof Told ? e : new Told('Gửi cá không thành công. Thử lại.');
    } finally {
      clearTimeout(timer);
      this.reply = null;
    }
  },
};
$('connect').onclick = () => link.ready ? link.disconnect() : link.connect();
function paintLink() {
  $('dot').style.background = {off: 'var(--food)', busy: 'var(--dim)', ready: 'var(--weed)'}[link.status];
  $('connect').textContent = link.ready ? 'Ngắt' : 'Kết nối';
  $('connect').disabled = link.status === 'busy';
  paintRelease();
  paintTank();
}

// ---------- Cảm biến nghiêng ----------
const tilt = {beta: null, gamma: null, gx: 0, gy: 9.8, live: false};
function onTilt(e) {
  if (e.beta === null || e.gamma === null) return;
  tilt.beta = e.beta;
  tilt.gamma = e.gamma;
  if (!tilt.live) { tilt.live = true; paintSensor(); }
  const b = e.beta * Math.PI / 180, g = e.gamma * Math.PI / 180;
  let x = 9.8 * Math.cos(b) * Math.sin(g), y = 9.8 * Math.sin(b); // trọng lực theo trục của máy
  // Nếu trình duyệt tự xoay màn hình thì xoay trọng lực theo.
  const a = (screen.orientation?.angle ?? window.orientation ?? 0) * Math.PI / 180;
  [x, y] = [x * Math.cos(a) + y * Math.sin(a), y * Math.cos(a) - x * Math.sin(a)];
  tilt.gx += (x - tilt.gx) * 0.35;
  tilt.gy += (y - tilt.gy) * 0.35;
}
addEventListener('deviceorientation', onTilt);
$('start').onclick = async () => {
  try {
    if (typeof DeviceOrientationEvent !== 'undefined' && DeviceOrientationEvent.requestPermission &&
        await DeviceOrientationEvent.requestPermission() !== 'granted') {
      say('Bạn chưa cho phép dùng cảm biến. Tải lại trang rồi chọn Cho phép.');
      return;
    }
  } catch { say('Trình duyệt không cho dùng cảm biến ở trang này.'); return; }
  try { // giữ màn hình dọc khi đang dốc (chỉ Chrome Android cho phép)
    await document.documentElement.requestFullscreen({navigationUI: 'hide'});
    await screen.orientation.lock('portrait');
  } catch { /* máy không hỗ trợ: trọng lực vẫn được xoay theo ở onTilt */ }
  setTimeout(() => { if (!tilt.live) say('Không nhận được tín hiệu nghiêng. Máy này có thể không có cảm biến.'); }, 1200);
  paintSensor();
};
document.addEventListener('fullscreenchange', paintSensor);
function paintSensor() {
  const canLock = !isApple && document.fullscreenEnabled;
  $('start').hidden = tilt.live && (!canLock || !!document.fullscreenElement);
  $('start').textContent = tilt.live ? 'Khoá màn hình dọc' : 'Bật cảm biến nghiêng';
}

// ---------- Canvas ----------
function fitCanvas(c) {
  const r = devicePixelRatio || 1, w = c.clientWidth, h = c.clientHeight;
  if (c.width !== Math.round(w * r) || c.height !== Math.round(h * r)) { c.width = Math.round(w * r); c.height = Math.round(h * r); }
  const g = c.getContext('2d');
  g.setTransform(r, 0, 0, r, 0, 0);
  g.clearRect(0, 0, w, h);
  return [g, w, h];
}
function strokes(g, list, place, k) {
  g.lineCap = g.lineJoin = 'round';
  g.globalCompositeOperation = 'lighten'; // màu sáng thắng, giống màn hình của bể
  for (const s of list) {
    g.strokeStyle = css(s.c);
    g.lineWidth = s.w * k;
    g.beginPath();
    s.p.forEach((p, i) => { const [x, y] = place(p); i ? g.lineTo(x, y) : g.moveTo(x, y); if (s.p.length === 1) g.lineTo(x + 0.1, y); });
    g.stroke();
  }
  g.globalCompositeOperation = 'source-over';
}
function swim(c, art, t, travel) {
  const [g, w, h] = fitCanvas(c);
  if (!art) return;
  const k = travel ? h / 84 : Math.min(w / 108, h / 76);
  let cx = w / 2, face = 1;
  if (travel) { cx += Math.max(w / 2 - 54 * k, 0) * Math.sin(t * 0.7); face = Math.max(-1, Math.min(1, Math.cos(t * 0.7) * 5)); }
  strokes(g, art.strokes, ([x, y]) => { // cùng công thức uốn thân với place() trong firmware
    const back = Math.max(0, Math.min(1, (48 - x) / 96)), amp = 0.8 + 4.2 * back * back, a = t * 6 - back * 3.6;
    return [cx + (x + y * Math.cos(a) * amp * 0.045) * k * face, h / 2 + (y + Math.sin(a) * amp) * k];
  }, k);
}

// ---------- Hũ đồ ăn ----------
const jar = {grains: [], w: 0, h: 0, exitAt: 0, out: [], sentAt: 0, calm: 0};
const open = () => ({top: tilt.gy < -1.5, left: tilt.gx < -5, right: tilt.gx > 5});
function fillJar() {
  while (jar.grains.length < 70) {
    const r = 7 + Math.random() * 4;
    jar.grains.push({x: r + Math.random() * (jar.w - 2 * r), y: r + Math.random() * jar.h * 0.5, r, vx: 0, vy: 0, c: `hsl(${26 + Math.random() * 14} 95% ${54 + Math.random() * 12}%)`});
  }
}
function stepJar(dt, now) {
  const {w, h, grains: gs} = jar, gate = open(), s = dt / 2;
  for (let n = 0; n < 2; n++) {
    for (const g of gs) {
      g.vx = (g.vx + tilt.gx * 170 * s) * 0.994;
      g.vy = (g.vy + tilt.gy * 170 * s) * 0.994;
      g.x += g.vx * s;
      g.y += g.vy * s;
    }
    for (let i = 0; i < gs.length; i++) for (let j = i + 1; j < gs.length; j++) {
      const a = gs[i], b = gs[j], dx = b.x - a.x, dy = b.y - a.y, min = a.r + b.r, d2 = dx * dx + dy * dy;
      if (d2 >= min * min || !d2) continue;
      const d = Math.sqrt(d2), nx = dx / d, ny = dy / d, push = (min - d) / 2;
      a.x -= nx * push; a.y -= ny * push; b.x += nx * push; b.y += ny * push;
      const rel = (b.vx - a.vx) * nx + (b.vy - a.vy) * ny;
      if (rel < 0) { const k = rel * 0.6; a.vx += k * nx; a.vy += k * ny; b.vx -= k * nx; b.vy -= k * ny; }
    }
    jar.grains = jar.grains.filter(g => {
      let exit = null;
      if (g.y < g.r) { if (gate.top) exit = g.x / w; g.y = g.r; g.vy = Math.abs(g.vy) * 0.25; }
      else if (g.y > h - g.r) { g.y = h - g.r; g.vy = -Math.abs(g.vy) * 0.25; g.vx *= 0.97; }
      if (g.x < g.r) { if (gate.left) exit = 0.22 + Math.random() * 0.16; g.x = g.r; g.vx = Math.abs(g.vx) * 0.25; }
      else if (g.x > w - g.r) { if (gate.right) exit = 0.62 + Math.random() * 0.16; g.x = w - g.r; g.vx = -Math.abs(g.vx) * 0.25; }
      if (exit === null || now - jar.exitAt < 45) return true;
      jar.exitAt = now;
      jar.out.push(exit);
      return false;
    });
  }
  if (jar.out.length && now - jar.sentAt > 120) {
    jar.sentAt = now;
    const batch = jar.out.splice(0, 8);
    navigator.vibrate?.(8);
    link.feed(batch.reduce((a, b) => a + b) / batch.length, batch.length);
  }
  jar.calm = gate.top || gate.left || gate.right ? 0 : jar.calm + dt;
  if (jar.grains.length < 6 && jar.calm > 0.8) fillJar();
}
function paintJar() {
  const [g, w, h] = fitCanvas($('jar'));
  if (w !== jar.w || h !== jar.h) { jar.w = w; jar.h = h; if (!jar.grains.length) fillJar(); }
  const gate = open();
  g.fillStyle = '#ffbe46';
  if (gate.top) g.fillRect(0, 0, w, 3);
  if (gate.left) g.fillRect(0, 0, 3, h);
  if (gate.right) g.fillRect(w - 3, 0, 3, h);
  for (const p of jar.grains) {
    g.fillStyle = p.c;
    g.beginPath(); g.arc(p.x, p.y, p.r, 0, 7); g.fill();
    g.fillStyle = '#ffffff66';
    g.beginPath(); g.arc(p.x - p.r * 0.3, p.y - p.r * 0.35, p.r * 0.22, 0, 7); g.fill();
  }
}
$('pinch').onclick = () => {
  navigator.vibrate?.(12);
  if (!link.ready) say('Kết nối với bể trước đã nhé.');
  link.feed(0.2 + Math.random() * 0.6, 4);
};

// ---------- Vẽ cá ----------
const pad = {list: [], art: null, ink: INKS[0], pen: 8, pointer: null, sending: false};
INKS.forEach((c, i) => {
  const b = document.createElement('button');
  b.className = 'ink'; b.style.setProperty('--c', css(c)); b.innerHTML = '<i></i>'; b.ariaLabel = `Màu ${i + 1}`;
  b.onclick = () => { pad.ink = c; paintTools(); };
  $('inks').append(b);
});
[[4, 'Nét mảnh'], [8, 'Nét vừa'], [15, 'Nét đậm']].forEach(([w, name]) => {
  const b = document.createElement('button');
  b.className = 'pen'; b.dataset.w = w; b.ariaLabel = name; b.innerHTML = `<i style="width:${w + 5}px;height:${w + 5}px"></i>`;
  b.onclick = () => { pad.pen = w; paintTools(); };
  $('pens').append(b);
});
function paintTools() {
  [...$('inks').children].forEach((b, i) => b.ariaPressed = INKS[i] === pad.ink);
  [...$('pens').children].forEach(b => b.ariaPressed = +b.dataset.w === pad.pen);
}
function paintPad() {
  const [g, w, h] = fitCanvas($('pad'));
  if (!pad.list.length) {
    const cx = w / 2, cy = h / 2, a = Math.min(w * 0.27, h * 0.5), b = a * 0.5;
    g.strokeStyle = '#223240'; g.lineWidth = 2;
    g.beginPath(); g.ellipse(cx, cy, a, b, 0, 0, 7); g.stroke();
    g.beginPath(); g.moveTo(cx - a, cy); g.lineTo(cx - a * 1.5, cy - b * 0.7); g.lineTo(cx - a * 1.5, cy + b * 0.7); g.closePath(); g.stroke();
    g.beginPath(); g.arc(cx + a * 0.6, cy - b * 0.2, 4, 0, 7); g.stroke();
    g.fillStyle = '#8aa3b2'; g.font = '16px system-ui,sans-serif'; g.textAlign = 'center';
    g.fillText('Vẽ cá quay đầu sang phải', cx, Math.min(cy + b + 34, h - 12));
  }
  strokes(g, pad.list, p => p, 1);
}
function drawn() {
  pad.art = pad.list.length ? Fish.fromDrawing(1, pad.list) : null;
  paintPad();
  paintRelease();
}
function paintRelease() {
  $('undo').disabled = $('clear').disabled = !pad.list.length || pad.sending;
  $('release').disabled = !pad.list.length || !link.ready || pad.sending;
  $('release').textContent = pad.sending ? 'Đang thả…' : link.ready ? 'Thả vào bể' : 'Kết nối để thả vào bể';
}
const at = e => { const r = $('pad').getBoundingClientRect(); return [Math.max(0, Math.min(r.width, e.clientX - r.left)), Math.max(0, Math.min(r.height, e.clientY - r.top))]; };
$('pad').onpointerdown = e => {
  if (pad.pointer !== null || pad.sending) return;
  if (pad.list.length >= Fish.MAX_STROKES) { say(`Tối đa ${Fish.MAX_STROKES} nét. Hoàn tác bớt để vẽ tiếp.`); return; }
  pad.pointer = e.pointerId;
  $('pad').setPointerCapture(e.pointerId);
  pad.list.push({c: pad.ink, w: pad.pen, p: [at(e)]});
  paintPad();
};
$('pad').onpointermove = e => {
  if (e.pointerId !== pad.pointer) return;
  const line = pad.list.at(-1).p, p = at(e), q = line.at(-1);
  if (Math.abs(p[0] - q[0]) + Math.abs(p[1] - q[1]) >= 2) { line.push(p); paintPad(); }
};
$('pad').onpointerup = $('pad').onpointercancel = e => { if (e.pointerId === pad.pointer) { pad.pointer = null; drawn(); } };
$('undo').onclick = () => { pad.list.pop(); drawn(); };
$('clear').onclick = () => { pad.list = []; drawn(); };
$('release').onclick = async () => {
  pad.sending = true;
  paintRelease();
  try {
    let id;
    do id = 1 + Math.floor(Math.random() * 0xfffe); while (saved.some(f => f.id === id));
    const art = Fish.fromDrawing(id, pad.list);
    await link.release(art);
    saved.unshift(art);
    keep();
    pad.list = [];
    say('Cá đã vào bể. Cho ăn để cá lớn nhé!');
  } catch (e) { say(e.message); } finally { pad.sending = false; drawn(); paintTank(); }
};

// ---------- Trong bể ----------
let saved = [];
try { saved = JSON.parse(localStorage.getItem('fish')) || []; } catch { /* bộ nhớ trình duyệt bị chặn */ }
function keep() { try { localStorage.setItem('fish', JSON.stringify(saved)); } catch { say('Trình duyệt không cho lưu bản vẽ.'); } }
let thumbs = [];
const el = (tag, text, props) => Object.assign(document.createElement(tag), {textContent: text ?? '', ...props});
const act = job => async () => { try { await job(); } catch (e) { say(e instanceof Told ? e.message : 'Bể không nhận lệnh. Thử lại.'); } };
function fishRow(art, middle, ...buttons) {
  const row = el('div', '', {className: 'fish'}), c = el('canvas');
  if (art) thumbs.push([c, art]);
  row.append(c, middle, ...buttons);
  return row;
}
function paintTank() {
  const box = $('inside'), {tank} = link, inTank = new Set(link.ready ? tank.fish.map(f => f.id) : []);
  box.replaceChildren();
  thumbs = [];
  if (link.ready) {
    box.append(el('h2', 'Cá ký tự <o)))><'));
    const seg = el('div', '', {className: 'seg'});
    for (let i = 0; i <= 3; i++) seg.append(el('button', i, {ariaPressed: i === tank.glyphs, onclick: act(() => link.send(Fish.glyphs(i)))}));
    box.append(seg, el('h2', `Cá bạn vẽ: ${tank.fish.length}/${tank.capacity}`));
    if (!tank.fish.length) box.append(el('p', 'Chưa có con nào. Sang mục Vẽ cá để thả con đầu tiên.', {className: 'dim'}));
    for (const f of tank.fish) {
      const m = el('div', f.growth >= 100 ? 'Đã lớn hết cỡ' : `Lớn ${f.growth}%`), bar = el('div', '', {className: 'bar'}), fill = el('i');
      fill.style.width = f.growth + '%';
      bar.append(fill);
      m.append(bar);
      box.append(fishRow(saved.find(s => s.id === f.id), m, el('button', 'Vớt ra', {className: 'link', onclick: act(() => link.send(Fish.remove(f.id)))})));
    }
  } else box.append(el('p', 'Kết nối với bể để xem cá đang nuôi.', {className: 'dim'}));
  const rest = saved.filter(f => !inTank.has(f.id));
  if (rest.length) box.append(el('h2', 'Đã vẽ, chưa ở trong bể'));
  for (const f of rest) box.append(fishRow(f, el('div'),
    el('button', 'Thả lại', {className: 'link', disabled: !link.ready, onclick: act(() => link.release(f))}),
    el('button', 'Xoá', {className: 'link', onclick: () => { if (confirm('Xoá bản vẽ này? Không lấy lại được.')) { saved = saved.filter(s => s !== f); keep(); paintTank(); } }})));
}

// ---------- Thông tin máy ----------
const info = {};
function row(name) { const dd = el('dd', '…'); $('info').append(el('dt', name), dd); return info[name] = dd; }
['Nghiêng trước sau', 'Nghiêng trái phải', 'Bluetooth', 'Rung', 'Pin', 'Màn hình', 'Nhân xử lý', 'Mạng'].forEach(row);
info['Bluetooth'].textContent = navigator.bluetooth ? 'Dùng được' : 'Không hỗ trợ';
info['Rung'].textContent = 'vibrate' in navigator ? 'Dùng được' : 'Không hỗ trợ';
info['Nhân xử lý'].textContent = navigator.hardwareConcurrency || 'Không rõ';
if (navigator.getBattery) navigator.getBattery().then(b => {
  const show = () => info['Pin'].textContent = `${Math.round(b.level * 100)}%${b.charging ? ', đang sạc' : ''}`;
  show(); b.onlevelchange = b.onchargingchange = show;
}).catch(() => info['Pin'].textContent = 'Không rõ'); else info['Pin'].textContent = 'Trình duyệt không cho xem';
function paintInfo() {
  const deg = v => v === null ? 'Chưa có tín hiệu' : `${Math.round(v)}°`;
  info['Nghiêng trước sau'].textContent = deg(tilt.beta);
  info['Nghiêng trái phải'].textContent = deg(tilt.gamma);
  info['Màn hình'].textContent = `${screen.width} × ${screen.height}`;
  info['Mạng'].textContent = navigator.onLine ? 'Đang có mạng' : 'Mất mạng';
}

// ---------- Khung chính ----------
let tab = 'feed', last = 0;
document.querySelectorAll('nav button').forEach(b => b.onclick = () => {
  tab = b.dataset.tab;
  document.querySelectorAll('nav button').forEach(x => x.ariaSelected = x === b);
  document.querySelectorAll('section').forEach(s => s.classList.toggle('on', s.id === tab));
  if (tab === 'draw') paintPad();
});
const still = matchMedia('(prefers-reduced-motion: reduce)');
function frame(now) {
  const dt = Math.min((now - last) / 1000, 0.033), t = still.matches ? 0 : now / 1000;
  last = now;
  if (tab === 'feed') { paintJar(); stepJar(dt, now); }
  if (tab === 'draw') swim($('swim'), pad.art, t, !still.matches);
  if (tab === 'tank') { paintInfo(); for (const [c, art] of thumbs) swim(c, art, t, false); }
  requestAnimationFrame(frame);
}
addEventListener('resize', () => { if (tab === 'draw') paintPad(); });
paintTools();
drawn();
paintLink();
paintSensor();
requestAnimationFrame(frame);
