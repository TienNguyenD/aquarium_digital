// Tạo gói lệnh bằng đúng mã của bản web, để thử web và firmware có hiểu nhau không.
const Fish = require('../../docs/fish.js');
const arc = (cx, cy, rx, ry, a, b, n = 40) =>
  Array.from({length: n + 1}, (_, i) => [cx + rx * Math.cos(a + (b - a) * i / n), cy + ry * Math.sin(a + (b - a) * i / n)]);
const PI = Math.PI;
const clown = [
  {c: 0xFF7A3C, w: 8, p: arc(220, 150, 90, 50, 0, 2 * PI)},
  {c: 0xFF7A3C, w: 8, p: [[130, 150], [70, 105], [78, 150], [70, 195], [130, 150]]},
  {c: 0xF4F8FA, w: 15, p: arc(230, 150, 12, 38, -1.4, 1.4)},
  {c: 0xF4F8FA, w: 15, p: arc(180, 150, 10, 34, -1.4, 1.4)},
  {c: 0xF4F8FA, w: 8, p: arc(278, 138, 7, 7, 0, 2 * PI, 12)},
  {c: 0xFFBE46, w: 8, p: [[190, 102], [205, 75], [240, 85], [255, 106]]},
];
const angel = [
  {c: 0xBE82FF, w: 4, p: arc(200, 150, 60, 70, 0, 2 * PI)},
  {c: 0xBE82FF, w: 4, p: [[140, 150], [100, 110], [100, 190], [140, 150]]},
  {c: 0x28EB96, w: 4, p: arc(230, 130, 6, 6, 0, 2 * PI, 12)},
];
[clown, angel].forEach((drawing, i) => {
  for (const p of Fish.packets(Fish.encode(Fish.fromDrawing(300 + i, drawing)))) console.log(p.join(' '));
});
