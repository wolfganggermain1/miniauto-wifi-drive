// Screenshots of the merged page against mock_server.js.   node mock_server.js &   node shots.js
// Review fixes (6 Dec 2026): narrow landscape sizes, one picture per stop reason and per new message; PORT= to use another mock.
// PLAYWRIGHT = where Playwright is, if node cannot find it. OUT = the folder for the pictures (default: miniauto-page-shots in the temp folder).
const pw = require(process.env.PLAYWRIGHT || 'playwright'), path = require('path');
const PORT = process.env.PORT || '8793', BASE = 'http://127.0.0.1:' + PORT, OUT = process.env.OUT || path.join(require('os').tmpdir(), 'miniauto-page-shots');
const SIZES = [[320, 568], [360, 640], [390, 844], [844, 390], [360, 560], [568, 320], [640, 360], [667, 375]];   // 360x560 = a 360x640 phone with the browser's bars showing
const sleep = ms => new Promise(r => setTimeout(r, ms)), mock = q => fetch(BASE + '/mock?' + q).then(r => r.json());
(async () => {
  const browser = await pw.chromium.launch();
  for (const [w, h] of SIZES) {
    const ctx = await browser.newContext({ viewport: { width: w, height: h }, deviceScaleFactor: 2, hasTouch: true, isMobile: true });
    await ctx.route(u => u.port === '81', r => { const u = new URL(r.request().url()); u.port = PORT; r.continue({ url: u.href }); });
    const page = await ctx.newPage(), shot = n => page.screenshot({ path: path.join(OUT, `merged_${w}x${h}_${n}.png`) });
    await mock('reset=1'); await page.goto(BASE + '/merged'); await sleep(1000); await shot('idle');
    if (w === 390) await page.screenshot({ path: path.join(OUT, 'merged_390x844_full.png'), fullPage: true });
    const b = await page.locator('[aria-label="Forward"]').boundingBox(); await page.mouse.move(b.x + b.width / 2, b.y + b.height / 2);
    await page.mouse.down(); await sleep(700); await shot('driving'); await page.mouse.up(); await sleep(400);
    await mock('auto=3'); await sleep(900); await shot('selfdriving');
    await mock('reset=1'); await sleep(700); await page.locator('#line').click(); await sleep(300); await shot('starting'); await sleep(1500); await shot('following');
    await mock('line=3&why=5'); await sleep(900); await shot('line_lost');
    await mock('reset=1'); await sleep(5200); await mock('lineResult=2'); await page.locator('#line').click(); await sleep(2400); await shot('sensor_not_found');
    for (const [k, n] of [[1, 'end_of_line'], [2, 'something_in_the_way'], [3, 'battery_low'], [6, 'distance_sensor'], [7, 'three_minutes']]) {
      await mock('reset=1'); await sleep(5200); await mock('line=1'); await sleep(800); await mock('line=0&why=' + k); await sleep(800); await shot('why_' + n);
    }
    await mock('reset=1'); await sleep(5200); await mock('drv=1'); await sleep(800); await shot('other_phone'); await mock('drv=0');
    await mock('link=0'); await sleep(800); await page.locator('#stop2').click(); await sleep(700); await shot('stop_not_confirmed'); await mock('link=1'); await sleep(1200);
    await mock('reset=1'); await sleep(5200); await mock('lineIgnore=1'); await page.locator('#line').click(); await sleep(3800); await shot('did_not_start');
    await mock('reset=1'); await mock('dead=1'); await sleep(5600); await shot('no_car');
    await ctx.close();
  }
  await browser.close(); await mock('reset=1');
})().catch(e => { console.error(e); process.exit(1); });
