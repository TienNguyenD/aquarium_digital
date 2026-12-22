"""Thử bản web trong Chrome với cảm biến nghiêng và bể giả lập.

pip install playwright && playwright install chromium
python3 tool/test_web.py [thư mục lưu ảnh chụp]
"""
import asyncio, functools, http.server, math, pathlib, sys, threading
from playwright.async_api import async_playwright

DOCS = pathlib.Path(__file__).resolve().parent.parent / "docs"
SHOTS = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else None

# Bể giả: nói cùng giao thức với firmware và báo lỗi nếu web gọi hai thao tác GATT cùng lúc.
FAKE_TANK = """
window.sent = []; window.full = false;
let busy = false, evt, state = [1, 1, 6, 0], rx = [];
const op = async f => { if (busy) throw new DOMException('GATT busy', 'NetworkError'); busy = true; await new Promise(r => setTimeout(r, 8)); busy = false; return f && f(); };
const fire = b => evt.oncharacteristicvaluechanged({target: {value: new DataView(new Uint8Array(b).buffer)}});
function got(b) {
  sent.push([...b]);
  if (b[0] === 2) rx = [];
  if (b[0] === 3) rx.push(...b.slice(2));
  if (b[0] === 4) setTimeout(() => {
    if (full) return fire([3, 1, 0]);
    state = [1, state[1], 6, state[3] + 1, ...state.slice(4), rx[1], rx[2], 40];
    fire([2, rx[1], rx[2]]); fire([1, 0, 0]);
  }, 30);
  if (b[0] === 5) { state = [1, state[1], 6, 0]; setTimeout(() => fire([1, 0, 0]), 20); }
  if (b[0] === 6) { state[1] = b[1]; setTimeout(() => fire([1, 0, 0]), 20); }
}
const write = b => op(() => got(b));
const chars = {2: {writeValueWithResponse: write, writeValueWithoutResponse: write},
  3: {readValue: () => op(() => new DataView(new Uint8Array(state).buffer))}, 4: evt = {startNotifications: () => op()}};
const dev = new EventTarget();
window.dropLink = () => dev.dispatchEvent(new Event('gattserverdisconnected'));
dev.gatt = {connect: async () => ({getPrimaryService: async () => ({getCharacteristic: async u => chars[u[7]]})}), disconnect: dropLink};
Object.defineProperty(navigator, 'bluetooth', {value: {requestDevice: async () => dev}, configurable: true});
"""


def check(name, ok, detail=""):
    print(("ĐẠT  " if ok else "HỎNG ") + name, detail)
    if not ok:
        check.failed = True


check.failed = False


async def main(port):
    async with async_playwright() as p:
        browser = await p.chromium.launch()
        ctx = await browser.new_context(viewport={"width": 390, "height": 780}, has_touch=True, is_mobile=True)
        page = await ctx.new_page()
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        await page.add_init_script(FAKE_TANK)
        await page.goto(f"http://127.0.0.1:{port}/")

        async def shot(name):
            if SHOTS:
                SHOTS.mkdir(parents=True, exist_ok=True)
                await page.screenshot(path=str(SHOTS / f"{name}.png"))

        async def hold(beta, gamma):
            await page.evaluate(
                "([b, g]) => { clearInterval(window.t); window.t = setInterval(() => dispatchEvent("
                "new DeviceOrientationEvent('deviceorientation', {alpha: 0, beta: b, gamma: g})), 16) }", [beta, gamma])

        await hold(85, 0)
        await page.click("#connect")
        await page.wait_for_timeout(1500)
        check("kết nối", await page.inner_text("#status") == "Đã kết nối với bể")

        for name, beta, gamma, want in [("cầm thẳng", 85, 0, None), ("nằm ngửa", 5, 0, None), ("dốc phải", 20, 55, "phai"),
                                        ("dốc trái", 20, -55, "trai"), ("úp đầu", -45, 0, "roi")]:
            await page.evaluate("sent.length = 0")
            await hold(beta, gamma)
            await page.wait_for_timeout(2500)
            feeds = [s for s in await page.evaluate("sent") if s[0] == 1]
            x = sum(f[1] for f in feeds) / len(feeds) / 255 if feeds else None
            ok = {None: x is None, "phai": x is not None and x > 0.55, "trai": x is not None and x < 0.45, "roi": x is not None}[want]
            check(name, ok, f"hạt={sum(f[2] for f in feeds)} x={x if x is None else round(x, 2)}")
            await shot(name.replace(" ", "_"))
            await hold(85, 0)
            await page.wait_for_timeout(2500)

        await page.click("[data-tab=draw]")
        box = await page.locator("#pad").bounding_box()
        cx, cy = box["x"] + box["width"] / 2, box["y"] + box["height"] / 2
        await page.mouse.move(cx + 90, cy)
        await page.mouse.down()
        for i in range(37):
            await page.mouse.move(cx + 90 * math.cos(i / 36 * 2 * math.pi), cy + 50 * math.sin(i / 36 * 2 * math.pi))
        await page.mouse.up()
        await shot("ve_ca")
        await page.evaluate("full = true")
        await page.click("#release")
        await page.wait_for_timeout(1500)
        check("bể đầy thì báo", "đủ cá" in await page.inner_text("#say"))
        await page.evaluate("full = false; sent.length = 0")
        await page.click("#release")
        await page.wait_for_timeout(1500)
        check("thả cá", "đã vào bể" in await page.inner_text("#say"))
        check("gói tối đa 20 byte", max(len(s) for s in await page.evaluate("sent")) <= 20)

        await page.click("[data-tab=tank]")
        await page.wait_for_timeout(300)
        await shot("trong_be")
        await page.get_by_role("button", name="Vớt ra").click()
        await page.wait_for_timeout(300)
        check("vớt cá", await page.get_by_role("button", name="Thả lại").count() == 1)
        await page.evaluate("dropLink()")
        await page.wait_for_timeout(3000)
        check("tự nối lại", await page.inner_text("#status") == "Đã kết nối với bể")
        check("không có lỗi JavaScript", not errors, str(errors) if errors else "")
        await browser.close()


class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Quiet, directory=str(DOCS)))
threading.Thread(target=server.serve_forever, daemon=True).start()
asyncio.run(main(server.server_port))
sys.exit(check.failed)
