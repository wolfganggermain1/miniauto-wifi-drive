// Tests of the merged page (the HTML inside robot_wifi/page.h) against mock_server.js.   node mock_server.js &   node check.js
// Part 1: the same finger actions on the original page and the merged page must send the same requests.
// Part 2: Follow line, both modes, messages, STOP, lost car. Part 3: no element moves between states.
// PLAYWRIGHT = where Playwright is, if it is not installed where node can find it. PORT = the mock's port (default 8793).
const pw = require(process.env.PLAYWRIGHT || 'playwright');
const PORT = process.env.PORT || '8793', BASE = 'http://127.0.0.1:' + PORT, sleep = ms => new Promise(r => setTimeout(r, ms));
const mock = q => fetch(BASE + '/mock?' + q).then(r => r.json());
const tidy = l => l.map(u => u.replace(/[?&]n=\d+/, '')).join('  ');
let pass = 0, fail = 0;
const ok = (c, name, extra) => { if (c) pass++; else fail++; console.log((c ? 'PASS ' : 'FAIL ') + name + (c || !extra ? '' : '   <- ' + extra)); };
async function open(browser, url, w, h) {
  const ctx = await browser.newContext({ viewport: { width: w, height: h }, hasTouch: true, isMobile: true });
  await ctx.route(u => u.port === '81', r => { const u = new URL(r.request().url()); u.port = PORT; r.continue({ url: u.href }); });
  const page = await ctx.newPage(); await mock('reset=1'); await page.goto(BASE + url); await sleep(900);
  return { ctx, page };
}
const strip = page => page.evaluate(() => ({ big: document.getElementById('big').textContent, sub: document.getElementById('statusText').textContent, cls: document.getElementById('ban').className }));
const face = page => page.evaluate(() => { const b = document.getElementById('line'); return { t: b.querySelector('b').textContent, is: b.classList.contains('is'), name: b.firstChild.textContent.trim(),
  run: document.getElementById('autoOn').classList.contains('run'), on: document.getElementById('autoOn').textContent, hot: document.getElementById('autoOff').classList.contains('hot'), mode: document.getElementById('mode').textContent }; });
const logSince = async () => tidy((await mock('')).log);
const clearLog = async () => { await mock('reset=1'); await sleep(700); };

async function parity(browser) {
  const out = {};
  for (const ver of ['before', 'after']) {
    const { ctx, page } = await open(browser, ver === 'before' ? '/' : '/merged', 390, 844);
    const mid = async sel => { const b = await page.locator(sel).first().boundingBox(); return [b.x + b.width / 2, b.y + b.height / 2]; };
    const F = '[aria-label="Forward"]', rows = [];
    const sent = async (name, act) => { await clearLog(); await act(); await sleep(900); rows.push([name, await logSince()]); };
    const hold = async (sel, ms) => { const [x, y] = await mid(sel); await page.mouse.move(x, y); await page.mouse.down(); await sleep(ms); await page.mouse.up(); };
    await sent('hold Forward 500 ms, let go', () => hold(F, 500));
    await sent('tap Forward 40 ms (too short)', () => hold(F, 40));
    await sent('press Forward and swipe 30 px at once', async () => { const [x, y] = await mid(F); await page.mouse.move(x, y); await page.mouse.down(); await page.mouse.move(x, y + 30); await sleep(300); await page.mouse.up(); });
    await sent('hold Forward, slide off, keep finger down', async () => { const [x, y] = await mid(F); await page.mouse.move(x, y); await page.mouse.down(); await sleep(350); await page.mouse.move(x, y - 200, { steps: 4 }); await sleep(500); await page.mouse.up(); });
    for (const a of [135, 45, 180, 0, 225, 270, 315]) await sent('hold arrow ' + a, () => hold(`[data-a="${a}"]`, 300));
    await sent('hold turn/spin left', () => hold('[data-r="1"]', 400));
    await sent('hold turn/spin right', () => hold('[data-r="-1"]', 400));
    await sent('STOP (pad)', () => page.locator('#stop').click());
    await sent('STOP while holding Forward', async () => { const [x, y] = await mid(F); await page.mouse.move(x, y); await page.mouse.down(); await sleep(400); await page.evaluate(() => document.getElementById('stop').dispatchEvent(new PointerEvent('pointerdown', { bubbles: true, cancelable: true }))); await sleep(600); await page.mouse.up(); });
    await sent('Start self-driving, then Stop self-driving', async () => { await page.locator('#autoOn').click(); await sleep(500); await page.locator('#autoOff').click(); });
    await sent('Speed slider to 35 then hold Forward', async () => { await page.evaluate(() => { const e = document.getElementById('speed'); e.value = 35; e.dispatchEvent(new Event('input')); e.dispatchEvent(new Event('change')); }); await hold(F, 300); });
    await sent('Avoid toggle, Light on, colour, claw Middle', async () => { await page.locator('#avoid').click(); await sleep(300); await page.locator('#light').click(); await sleep(300); await page.evaluate(() => { const e = document.getElementById('hue'); e.value = 0; e.dispatchEvent(new Event('change')); }); await sleep(300); await page.locator('#gripReset').click(); });
    await sent('claw Open tap, Close tap', async () => { for (const id of ['#gripOpen', '#gripClose']) { await page.locator(id).evaluate(e => e.scrollIntoView({ block: 'center' })); await hold(id, 60); await sleep(300); } });
    await sent('Take a photo', async () => { await page.locator('#snap').evaluate(e => e.scrollIntoView({ block: 'center' })); await page.locator('#snap').click(); await sleep(1500); });
    await page.locator('summary').evaluate(e => e.scrollIntoView({ block: 'center' })); await page.locator('summary').click();
    for (const [i, s] of [[0, 1], [0, -1], [1, 1], [1, -1], [2, 1], [2, -1], [3, 1], [3, -1]]) await sent(`wheel test ${i} ${s}`, async () => { const sel = `button.w[data-i="${i}"][data-s="${s}"]`; await page.locator(sel).evaluate(e => e.scrollIntoView({ block: 'center' })); await hold(sel, 400); });
    await sent('trim slider to 5', async () => { await page.evaluate(() => { const e = document.getElementById('trim'); e.value = 5; e.dispatchEvent(new Event('input')); e.dispatchEvent(new Event('change')); }); });
    await sent('page hidden while holding Forward', async () => { await page.evaluate(() => scrollTo(0, 0)); const [x, y] = await mid(F); await page.mouse.move(x, y); await page.mouse.down(); await sleep(400); await page.evaluate(() => window.dispatchEvent(new Event('pagehide'))); await sleep(500); await page.mouse.up(); });
    out[ver] = rows; await ctx.close();
  }
  // a held button repeats every 150 ms, so the number of repeats may differ by one between two runs: compare the set and order of distinct requests
  const shape = l => l.split('  ').filter((u, i, a) => u !== a[i - 1]).join('  ');
  out.before.forEach(([n, l], i) => ok(shape(l) === shape(out.after[i][1]), 'same requests as original: ' + n, 'orig [' + shape(l) + '] merged [' + shape(out.after[i][1]) + ']'));
}

async function line(browser, w, h) {
  const T = `[${w}] `;
  const { ctx, page } = await open(browser, '/merged', w, h);
  const boxes = () => page.evaluate(() => Array.prototype.map.call(document.querySelectorAll('main *, #bar, #bar *'), (el, i) => { const r = el.getBoundingClientRect(); return [i + ' ' + el.tagName + '#' + el.id, r.left, r.top + scrollY, r.width, r.height].join(','); }));
  const snaps = {}; const snap = async n => { snaps[n] = await boxes(); };
  const tap = sel => page.locator(sel).click();
  let f, s, log;
  // layout facts
  const fit = await page.evaluate(() => { const b = document.getElementById('line'), r = b.getBoundingClientRect(), a = document.getElementById('autoOn').getBoundingClientRect(), o = document.getElementById('autoOff').getBoundingClientRect();
    const rg = document.createRange(); rg.selectNodeContents(b); const t = rg.getBoundingClientRect();
    return { same: Math.abs(r.width - a.width) < 1 && r.height === a.height && r.height === o.height && r.top === a.top, between: a.right <= r.left && r.right <= o.left, inside: t.left >= r.left && t.right <= r.right + .5 && t.top >= r.top && t.bottom <= r.bottom + .5, cut: b.scrollWidth > b.clientWidth + 1 || b.scrollHeight > b.clientHeight + 1, r: [r.width, r.height], t: [t.width, t.height] }; });
  ok(fit.same && fit.between, T + 'Follow line is between Start and Stop self-driving, same size', JSON.stringify(fit));
  f = await face(page); ok(f.name === 'Follow line' && f.t === 'Tap to start' && !f.is, T + 'idle face: Follow line / Tap to start', JSON.stringify(f));
  await snap('idle');
  // every face must fit (no truncation)
  for (const txt of ['Tap to start', 'Starting…', 'Following – tap to stop', 'Stopping…']) {
    const r = await page.evaluate(t => { const b = document.getElementById('line'), old = b.querySelector('b').textContent; b.querySelector('b').textContent = t; const rg = document.createRange(); rg.selectNodeContents(b); const q = rg.getBoundingClientRect(), r = b.getBoundingClientRect(); const res = { okk: q.left >= r.left && q.right <= r.right + .5 && q.top >= r.top + 1 && q.bottom <= r.bottom - 1 && b.scrollWidth <= b.clientWidth + 1, q: [q.width, q.height], r: [r.width, r.height] }; b.querySelector('b').textContent = old; return res; }, txt);
    ok(r.okk, T + 'label fits un-clipped: "' + txt + '"', JSON.stringify(r));
  }
  // start
  await clearLog(); await tap('#line'); f = await face(page);
  ok(f.t === 'Starting…', T + 'tap: Starting… at once', f.t);
  await sleep(600); f = await face(page); ok(f.t === 'Starting…', T + 'still Starting… while the car has not taken it (mock: 1 s)', f.t);
  await sleep(1200); f = await face(page); s = await strip(page); log = await logSince();
  ok(log === '/l?on=1&h=1', T + 'start sends /l?on=1&h=<stop count> once', log);
  ok(f.t === 'Following – tap to stop' && f.is && !f.run && f.mode === 'Line', T + 'face: Following – tap to stop, Mode tile Line', JSON.stringify(f));
  ok(s.big === 'Following the line' && s.cls === 'line', T + 'strip: Following the line', JSON.stringify(s));
  await snap('following');
  // stop by tapping
  await clearLog(); await mock('line=1'); await sleep(800); await mock('log=0');
  await tap('#line'); f = await face(page); await sleep(900); log = await logSince(); const f2 = await face(page);
  ok(/\/l\?on=0/.test(log) && !/on=1/.test(log), T + 'tap again sends /l?on=0', log);
  ok(f2.t === 'Tap to start' && !f2.is, T + 'face back to Tap to start', JSON.stringify(f2));
  // stop retried through lost answers
  await clearLog(); await mock('line=1'); await sleep(800); await mock('drop=4');
  await tap('#line'); await sleep(250); f = await face(page); s = await strip(page);
  ok(f.t === 'Stopping…', T + 'while the stop is unanswered the face says Stopping…', f.t);
  ok(/Trying to stop|Stopping/.test(s.big) && s.cls === 'bad', T + 'strip says Stopping / Trying to stop the car', JSON.stringify(s));
  await snap('stopping');
  await sleep(2500); log = await logSince(); f = await face(page);
  ok((log.match(/\/l\?on=0/g) || []).length === 5 && (await mock('')).line === 0, T + 'stop sent 5 times (4 lost, 5th answered), car stopped', log);
  ok(f.t === 'Tap to start', T + 'face Tap to start after the retried stop', f.t);
  // second tap while stopping never starts again
  await clearLog(); await mock('line=1'); await sleep(800); await mock('drop=6');
  await tap('#line'); await sleep(150); await tap('#line'); await sleep(150); await tap('#line'); await sleep(2500); log = await logSince();
  ok(!/on=1/.test(log) && (await mock('')).line === 0, T + 'triple tap while stopping never restarts', log);
  // red STOP (pad) and STOP bar while following
  for (const id of ['#stop', '#stop2']) {
    await clearLog(); await mock('line=1'); await sleep(800);
    await tap(id); await sleep(120); s = await strip(page); await sleep(800); log = await logSince(); f = await face(page);
    ok(/^\/stop/.test(log) && (await mock('')).line === 0, T + 'red STOP ' + id + ' while following sends /stop and ends it', log);
    ok(f.t === 'Tap to start' && /Stop/.test(s.big) && s.cls === 'bad', T + 'STOP ' + id + ': strip red, face back to Tap to start', JSON.stringify([s, f]));
    await sleep(2600);
  }
  // red STOP retried through lost answers while following
  await clearLog(); await mock('line=1'); await sleep(800); await mock('drop=3'); await tap('#stop2'); await sleep(2200); log = await logSince();
  ok((log.match(/\/stop/g) || []).length === 4 && (await mock('')).line === 0, T + 'STOP bar retried through 3 lost answers', log);
  await sleep(2600);
  // messages
  for (const [code, text] of [[2, 'Line sensor not found.'], [3, 'Line lost. Put the car on the line.']]) {
    // review 2 (R17): as the car, the mock reports 1 ("following") during the 3 s check (after the 1 s hand-over), then the result
    await clearLog(); await mock('lineResult=' + code); await tap('#line'); await sleep(2200); f = await face(page); let m0 = await mock('');
    ok(m0.line === 1 && m0.lrun === 1 && f.t === 'Following – tap to stop', T + 'R17: during the car\'s 3 s check the mock reports 1 (one run counted), the page shows it', JSON.stringify([m0.line, m0.lrun, f.t]));
    await sleep(2800); s = await strip(page); f = await face(page);   // then the result, and the page's next status (every 0.5 s)
    ok(s.big === text && s.cls === 'warn', T + 'message in the strip: ' + text, JSON.stringify(s));
    ok(f.t === 'Tap to start' && !f.is, T + 'face Tap to start after: ' + text, f.t);
    const clip = await page.evaluate(() => { const b = document.getElementById('big'); return b.scrollHeight > b.clientHeight + 1 || b.scrollWidth > b.clientWidth + 1; });
    ok(!clip, T + 'message not clipped in the strip: ' + text);
    await snap('msg' + code);
    await sleep(5200); s = await strip(page); ok(s.big !== text, T + 'message clears by itself: ' + text, s.big);
  }
  // line lost while following (the car stops by itself)
  await clearLog(); await tap('#line'); await sleep(1800); await mock('line=3'); await sleep(800); s = await strip(page); f = await face(page);
  ok(s.big === 'Line lost. Put the car on the line.' && f.t === 'Tap to start', T + 'line lost while following: message + face', JSON.stringify([s, f]));
  await sleep(5200);
  // refusals
  await clearLog(); await mock('denyGo=1'); await tap('#line'); await sleep(700); s = await strip(page); f = await face(page);
  ok(s.big === 'Another phone is driving.' && f.t === 'Tap to start', T + 'refusal: another phone is driving', JSON.stringify([s, f]));
  await clearLog(); await sleep(2600); await page.evaluate(() => 0); await mock('halt=7'); await sleep(50);   // the STOP count moved on before the page saw it
  await page.evaluate(() => 0);
  await clearLog(); await mock('denyGo=2'); await tap('#line'); await sleep(700); s = await strip(page); f = await face(page);
  ok(/^STOP was pressed/.test(s.big) && s.cls === 'bad' && f.t === 'Tap to start', T + 'refusal: STOP was pressed', JSON.stringify([s, f]));
  await clearLog(); await sleep(3600); await mock('denyGo=5'); await tap('#line'); await sleep(700); s = await strip(page); f = await face(page);
  ok(s.big === 'Tap Follow line again.' && f.t === 'Tap to start', T + 'refusal: late/bad request -> Tap Follow line again.', JSON.stringify([s, f]));
  await clearLog(); await sleep(2600); await mock('mv=6500'); await sleep(800); await mock('log=0'); const n0 = (await mock('')).log.length; await tap('#line'); await sleep(500); s = await strip(page);
  ok(/Battery too low to follow a line/.test(s.big) && (await mock('')).log.length === n0, T + 'low battery: refused on the page, nothing sent', JSON.stringify(s));
  // holding a drive button: Follow line refused
  await clearLog(); await sleep(3500);
  { const b = await page.locator('[aria-label="Forward"]').boundingBox(); await page.mouse.move(b.x + b.width / 2, b.y + b.height / 2); await page.mouse.down(); await sleep(400);
    await page.evaluate(() => document.getElementById('line').click()); await sleep(300); s = await strip(page); log = await logSince(); await snap('driving'); await page.mouse.up(); await sleep(600);
    ok(/Let go of the drive button first/.test(s.big) && !/\/l\?/.test(log), T + 'Follow line while holding an arrow: refused, nothing sent', JSON.stringify(s)); }
  // driving by hand while following: the arrow is sent (the car ends follow line on any M command)
  await clearLog(); await sleep(2800); await tap('#line'); await sleep(1800);
  { const b = await page.locator('[aria-label="Forward"]').boundingBox(); await page.mouse.move(b.x + b.width / 2, b.y + b.height / 2); await page.mouse.down(); await sleep(500); s = await strip(page); f = await face(page); await page.mouse.up(); await sleep(500);
    ok(s.big === 'You are driving' && f.t === 'Tap to start', T + 'arrow held while following: follow line ends, strip says You are driving', JSON.stringify([s, f])); }
  // both modes
  await clearLog(); await mock('auto=3'); await sleep(800); f = await face(page); s = await strip(page);
  ok(f.run && f.hot && !f.is && s.big === 'Self-driving', T + 'self-driving on: its buttons + strip, Follow line idle', JSON.stringify([f, s]));
  await snap('selfdriving');
  await tap('#line'); await sleep(1800); f = await face(page); s = await strip(page); log = await logSince(); let m = await mock('');
  ok(log === '/l?on=1&h=1' && m.auto === 0 && m.line === 1, T + 'Follow line while self-driving: /l?on=1 sent, car switches mode', log);
  ok(f.is && f.t === 'Following – tap to stop' && !f.run && !f.hot && s.big === 'Following the line', T + 'only Follow line shown on after the switch', JSON.stringify([f, s]));
  await mock('log=0'); const before = (await mock('')).log.length;
  await tap('#autoOn'); await sleep(1000); f = await face(page); s = await strip(page); m = await mock('');
  ok(/\/x\?on=1&h=1$/.test(tidy(m.log)) && m.line === 0 && m.auto >= 2, T + 'Start self-driving while following: /x?on=1 sent, car switches mode', tidy(m.log));
  ok(!f.is && f.t === 'Tap to start' && f.run && s.big === 'Self-driving', T + 'only self-driving shown on after the switch', JSON.stringify([f, s]));
  await tap('#autoOn'); await sleep(300); s = await strip(page); ok(s.big === 'It is already self-driving.', T + 'Start while self-driving still ignored (UX rule)', s.big);
  // a mock that (wrongly) reports both on: the page still shows one
  await clearLog(); await sleep(2600); await mock('auto=3'); await mock('line=1'); await sleep(800); f = await face(page); s = await strip(page);
  ok(f.is && !f.run && !f.hot && s.big === 'Following the line', T + 'both reported on: page shows one mode only', JSON.stringify([f, s]));
  // Stop self-driving while following: X|0 ends follow line too
  await clearLog(); await mock('line=1'); await sleep(800); await tap('#autoOff'); await sleep(900); f = await face(page); log = await logSince();
  ok(log === '/x?on=0' && f.t === 'Tap to start', T + 'Stop self-driving while following sends /x?on=0, page not stuck', log + ' ' + f.t);
  // start pending, then STOP: the start is dropped
  await clearLog(); await sleep(2600); await mock('drop=2'); await tap('#line'); await sleep(60); await tap('#stop2'); await sleep(2500); log = await logSince(); f = await face(page); m = await mock('');
  ok(m.line === 0 && f.t === 'Tap to start' && !/\/l\?on=1.*\/stop.*\/l\?on=1/.test(log), T + 'STOP right after a start: nothing starts later', log);
  // car link lost while following (module answers, car silent)
  await clearLog(); await sleep(2600); await tap('#line'); await sleep(1800); await mock('link=0'); await sleep(900); s = await strip(page); f = await face(page);
  ok(s.big === 'No car' && s.cls === 'bad' && f.t === 'Tap to start' && !f.is && f.mode === '–', T + 'car link lost while following: No car, face not Following', JSON.stringify([s, f]));
  await snap('linklost');
  await mock('link=1'); await sleep(900);
  // Wi-Fi gone while following: STOP still tries, page not stuck when it returns
  await clearLog(); await tap('#line'); await sleep(1800); await mock('dead=1'); await sleep(2200); s = await strip(page);
  ok(s.big === 'No car' && s.cls === 'bad', T + 'Wi-Fi lost while following: strip No car', JSON.stringify(s));
  await snap('nocar');
  await tap('#stop2'); await sleep(600); s = await strip(page); ok(/Trying to stop|Stopping/.test(s.big), T + 'Wi-Fi lost: STOP keeps trying', s.big);
  await mock('dead=0'); await sleep(1500); m = await mock(''); f = await face(page); s = await strip(page);
  ok(m.line === 0 && m.halt === 2 && f.t === 'Tap to start', T + 'Wi-Fi back: the STOP arrives, follow line off, page not stuck', JSON.stringify([m.line, m.halt, f, s]));
  // nothing moved
  const names = Object.keys(snaps); let moved = [];
  for (const n of names) snaps[n].forEach((b, i) => { if (b !== snaps.idle[i] && !/svg|use|path|SPAN#$|B#big|SPAN#statusText|^2 DIV#,/i.test(b)) moved.push(n + ': ' + snaps.idle[i] + ' -> ' + b); });
  ok(moved.length === 0, T + 'no element moves or resizes between ' + names.join(', ') + ' (' + snaps.idle.length + ' boxes)', moved.slice(0, 6).join(' | '));
  // STOP bar on screen, and nothing needed for driving under it
  await page.evaluate(() => scrollTo(0, 0)); await sleep(200);
  const lay = await page.evaluate(() => { const bar = document.getElementById('bar').getBoundingClientRect(); const bot = s => Math.max.apply(null, Array.prototype.map.call(document.querySelectorAll(s), e => e.getBoundingClientRect().bottom));
    return { barTop: bar.top, barBottom: bar.bottom, vh: innerHeight, drive: bot('#drv button, #slower, #faster, #speed'), modes: bot('#modes button'), sx: document.documentElement.scrollWidth, vw: innerWidth }; });
  ok(lay.barBottom <= lay.vh + .5 && lay.barTop < lay.vh, T + 'STOP bar on screen', JSON.stringify(lay));
  ok(lay.sx <= lay.vw, T + 'no sideways scroll', JSON.stringify(lay));
  console.log('     layout ' + w + 'x' + h + ': drive controls end ' + lay.drive + ', mode buttons end ' + lay.modes + ', STOP bar starts ' + lay.barTop);
  if (h > w) ok(lay.drive <= lay.barTop, T + 'arrows, spin, speed clear of the STOP bar on the first screen', JSON.stringify(lay));
  else ok(lay.drive <= lay.barTop, T + 'landscape: arrows and spin clear of the STOP bar (sticky pad)', JSON.stringify(lay));   // review: C20
  await reach(page, T);
  await ctx.close();
  return lay;
}

// Review fix C20/C5: every control can be scrolled to and is not covered (by the strip or the STOP bar), nothing sticks out sideways.
async function reach(page, T) {
  await page.evaluate(() => { document.querySelector('details').open = true; scrollTo(0, 0); });
  const r = await page.evaluate(async () => {
    const bad = [], wide = [];
    const els = document.querySelectorAll('main button, main input, main summary, #bar button');
    for (const el of els) {
      el.scrollIntoView({ block: 'center' }); await new Promise(r => setTimeout(r, 20));
      const b = el.getBoundingClientRect(), x = b.left + b.width / 2, y = b.top + b.height / 2;
      if (b.right > innerWidth + .5 || b.left < -.5) wide.push(el.id || el.textContent.trim().slice(0, 16));
      const hit = document.elementFromPoint(x, y);
      if (!hit || !(hit === el || el.contains(hit))) bad.push((el.id || el.textContent.trim().slice(0, 16)) + ' under ' + (hit ? hit.id || hit.tagName : 'nothing'));
    }
    document.querySelector('details').open = false; scrollTo(0, 0);
    return { n: els.length, bad, wide, sx: document.documentElement.scrollWidth, vw: innerWidth };
  });
  ok(r.bad.length === 0, T + 'every control (' + r.n + ') can be scrolled to and pressed, nothing covers it', r.bad.join('; '));
  ok(r.wide.length === 0 && r.sx <= r.vw, T + 'no control sticks out sideways, no sideways scroll', JSON.stringify(r));
}

// ---- Review fixes, 6 Dec 2026: the tests the referee asked for (C20-C22) and one per fixed page issue ----
const WHY = [null, 'End of the line.', 'Something is in the way.', 'Battery is low.', 'Line sensor not found.',
  'Line lost. Put the car on the line.', 'The distance sensor sees nothing.', 'Three minutes are up.', 'The car lost the Wi-Fi link.'];
const GIVE_UP = 'Could not reach the car: use its switch.', NOT_SURE = "STOP not confirmed: use the car's switch.";
const nonStatus = l => l.filter(u => !/^\/s(\?|$)/.test(u));
async function touchHold(cdp, x, y, ms) {
  await cdp.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x, y, id: 1 }] });
  await sleep(ms);
  await cdp.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] });
}
async function extra(browser, w, h) {
  const T = `[${w}x${h} review] `;
  const { ctx, page } = await open(browser, '/merged', w, h);
  const cdp = await ctx.newCDPSession(page);
  const mid = async sel => { const b = await page.locator(sel).first().boundingBox(); return [b.x + b.width / 2, b.y + b.height / 2]; };
  const tap = sel => page.locator(sel).click();
  const boxes = () => page.evaluate(() => Array.prototype.map.call(document.querySelectorAll('main *, #bar, #bar *'), (el, i) => { const r = el.getBoundingClientRect(); return [i + ' ' + el.tagName + '#' + el.id, r.left, r.top + scrollY, r.width, r.height].join(','); }));
  const snaps = {}; const snap = async n => { snaps[n] = await boxes(); };
  let s, f, log, m;
  const clr = async () => { await mock('clearlog=1&line=0&why=0&drv=0&link=1&failOff=0&noL=0&noLineField=0&lineIgnore=0&denyGo=0&lineResult=0'); await sleep(700); };
  const H = async () => (await mock('')).halt;
  let h0;
  await page.evaluate(() => scrollTo(0, 0)); await snap('idle');

  // C21: a hold by touch (not the mouse) drives and letting go stops
  await clr(); { const [x, y] = await mid('[aria-label="Forward"]'); await touchHold(cdp, x, y, 500); } await sleep(700); log = await logSince();
  ok(/^\/d\?a=90&s=25&r=0&h=1( |$)/.test(log) && /\/d\?a=90&s=0&r=0$/.test(log), T + 'touch hold on Forward drives, lifting the finger sends the stop', log);
  await clr(); { const [x, y] = await mid('[aria-label="Forward"]'); await touchHold(cdp, x, y, 40); } await sleep(500); log = await logSince();
  ok(log === '', T + 'a 40 ms touch tap does not drive', log);

  // C21: STOP bar pressed with a second finger while the first holds an arrow
  await clr(); h0 = await H();
  { const [x, y] = await mid('[aria-label="Forward"]'), [sx, sy] = await mid('#stop2');
    await cdp.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x, y, id: 1 }] }); await sleep(450);
    await cdp.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x, y, id: 1 }, { x: sx, y: sy, id: 2 }] }); await sleep(80);
    await cdp.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [{ x, y, id: 1 }] }); await sleep(700);
    s = await strip(page); m = await mock(''); const l = nonStatus(m.log.map(u => u.replace(/[?&]n=\d+/, '')));
    const at = l.indexOf('/stop');
    ok(at > 0 && m.halt === h0 + 1 && !l.slice(at + 1).some(u => /s=25/.test(u)), T + 'STOP bar with a second finger while the first holds Forward: /stop sent, no drive after it', l.join('  '));
    ok(s.big !== 'You are driving' && s.cls === 'bad', T + '... and the strip shows the STOP, not "You are driving"', JSON.stringify(s));
    await cdp.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] }); await sleep(400);
    log = nonStatus((await mock('')).log).slice(at + 1).join(' ');
    ok(!/s=25/.test(log), T + '... and lifting the first finger afterwards drives nothing', log); }
  await sleep(2600);

  // C2: an arrow pressed right after a STOP shows "You are driving", not a red "Stopped."
  await clr(); await tap('#stop2'); await sleep(450); s = await strip(page);
  ok(s.big === 'Stopped.', T + 'STOP answered: Stopped.', s.big);
  { const [x, y] = await mid('[aria-label="Forward"]'); await page.mouse.move(x, y); await page.mouse.down(); await sleep(450); s = await strip(page); log = await logSince(); await page.mouse.up(); }
  ok(s.big === 'You are driving' && s.cls === 'drive' && /s=25/.test(log), T + 'C2: arrow right after a STOP: strip says You are driving (the car drives)', JSON.stringify(s));
  await sleep(800);

  // C1: STOP while /l?on=0 and /x?on=0 keep failing: /stop is the next request out, and the strip recovers
  await clr(); await mock('line=1'); await sleep(800); await mock('failOff=1');
  await tap('#line'); await sleep(30); await tap('#autoOff'); await sleep(700);
  const before = (await mock('')).log.length; h0 = await H();
  const tp = await press(page); await sleep(250);   // review 2 (R19): timed from the press in the page to the arrival at the mock
  { const after = nonStatus((await mock('')).log.slice(before).map(u => u.replace(/[?&]n=\d+/, '')));
    const at = after.indexOf('/stop'), dt = await stopDelay(tp);
    ok(at >= 0 && at <= 1, T + 'C1: STOP while /l?on=0 and /x?on=0 fail: /stop is the next request out (at most the one already in flight before it)', after.join('  '));
    ok(dt >= 0 && dt < STOP_MS && (await mock('')).halt === h0 + 1, T + 'C1: ... /stop reaches the mock under ' + STOP_MS + ' ms after the press (was: under 600 ms), and the car is stopped', dt + ' ms'); }
  await sleep(1500); m = await mock(''); const n1 = m.log.length; await sleep(1500); m = await mock('');
  ok(!nonStatus(m.log.slice(n1)).some(u => /on=0/.test(u)), T + 'C1: after the STOP is answered the failing /l?on=0 and /x?on=0 are dropped (its /stop ends both)', nonStatus(m.log.slice(n1)).join(' '));
  s = await strip(page); f = await face(page);
  ok(s.big !== GIVE_UP && !/Trying/.test(s.big) && f.t === 'Tap to start', T + 'C4: the strip is not stuck afterwards', JSON.stringify([s, f]));
  await mock('failOff=0'); await sleep(2000);

  // C1: the original scenario: a stop for Follow line queued, then the module turns out to have no /l (404s)
  await clr(); await mock('line=1'); await sleep(800); await tap('#line'); await mock('noL=1'); await sleep(600);
  { const b = (await mock('')).log.length; await tap('#stop2'); await sleep(300); const a = nonStatus((await mock('')).log.slice(b));
    ok(a.length && a.slice(0, 2).some(u => /^\/stop/.test(u)), T + 'C1: /l?on=0 failing with 404: STOP still goes out at once', a.join(' ')); }
  await sleep(2500); s = await strip(page); ok(s.big !== GIVE_UP, T + 'C4: ... and the strip is not stuck on "Could not reach"', s.big);
  // C22: a module without Follow line: nothing is sent, the child is told
  await page.reload(); await sleep(1000); await clr(); await mock('noL=1'); await sleep(800);
  await tap('#line'); await sleep(400); s = await strip(page); log = await logSince(); f = await face(page);
  ok(/no Follow line/.test(s.big) && !/\/l\?/.test(log) && f.t === 'Tap to start', T + 'C22: module without /l (404, no "line"): Follow line sends nothing and says so', JSON.stringify([s, log]));
  h0 = await H(); await tap('#stop2'); await sleep(500); ok((await mock('')).halt === h0 + 1, T + 'C22: ... STOP still works there');
  await sleep(2600); await clr(); await mock('noLineField=1'); await sleep(800); await tap('#line'); await sleep(400); s = await strip(page); log = await logSince();
  ok(/no Follow line/.test(s.big) && !/\/l\?/.test(log), T + 'C22: module that never reports "line": nothing sent, says so', JSON.stringify([s, log]));
  await clr(); await sleep(3800);

  // C3: STOP with the car link down: never a false "Stopped."
  await clr(); await mock('link=0'); await sleep(800); await tap('#stop2'); await sleep(600); s = await strip(page);
  ok(s.big === NOT_SURE && s.cls === 'bad', T + 'C3: STOP with the car not answering: "' + NOT_SURE + '", not "Stopped."', JSON.stringify(s));
  await snap('notsure');
  await mock('link=1'); await sleep(1200); s = await strip(page); ok(s.big !== NOT_SURE, T + 'C4: once the car answers again the warning gives way to the live state', s.big);

  // C9 / C22: the car takes ~1 s, or never takes the start
  await clr(); await sleep(600); await mock('lineIgnore=1'); await tap('#line'); await sleep(1500); f = await face(page); s = await strip(page);
  ok(f.t === 'Starting…', T + 'C9: car has not taken the start yet: Starting…', f.t);
  await sleep(2600); f = await face(page); s = await strip(page);
  ok(s.big === 'Follow line did not start. Tap again.' && f.t === 'Tap to start', T + 'C9: start never taken: "Follow line did not start. Tap again."', JSON.stringify([s, f]));
  await snap('didnotstart'); await mock('lineIgnore=0'); await sleep(4200);

  // C10: a code kept from an earlier run is never re-announced (page load, or a start the car ignored)
  await clr(); await mock('line=3&why=5'); await page.reload(); await sleep(1600); s = await strip(page);
  ok(!/Line lost/.test(s.big), T + 'C10: page opened while the car still reports an old "line lost": no message', s.big);
  await mock('lineIgnore=1'); await tap('#line'); await sleep(2000); s = await strip(page);
  ok(!/Line lost/.test(s.big), T + 'C10: start ignored by the car while the old code is held: no "Line lost"', s.big);
  await mock('reset=1'); await sleep(4200);

  // A11 + reason codes: each "why" shown in plain words, unclipped, and nothing moves
  for (let k = 1; k < WHY.length; k++) {
    await clr(); await mock('line=1'); await sleep(800);
    await mock('line=' + (k === 4 ? 2 : k === 5 ? 3 : 0) + '&why=' + k); await sleep(800); s = await strip(page); f = await face(page);
    const clip = await page.evaluate(() => { const b = document.getElementById('big'), t = document.getElementById('statusText'); return b.scrollHeight > b.clientHeight + 1 || t.scrollHeight > t.clientHeight + 1; });
    ok(s.big === WHY[k] && s.cls === 'warn' && f.t === 'Tap to start' && !clip, T + 'stop reason ' + k + ': "' + WHY[k] + '"', JSON.stringify([s, f, clip]));
    await snap('why' + k); await mock('why=0&line=0'); await sleep(5200);
  }
  // the reason may arrive one status after the "not following" (two separate writes from the car)
  await clr(); await mock('line=1'); await sleep(800); await mock('line=0'); await sleep(600); await mock('why=2'); await sleep(800); s = await strip(page);
  ok(s.big === WHY[2], T + 'the reason still shows when it arrives one status late', s.big); await mock('why=0'); await sleep(5200);
  // stopped by this phone: no reason message, just the confirmation
  await clr(); await mock('line=1'); await sleep(800); await tap('#line'); await sleep(1500); s = await strip(page);
  ok(s.big === 'Line following stopped.' || s.cls !== 'warn', T + 'stopped by a tap: no "why" message', s.big);
  await sleep(3000);

  // C6: another phone driving
  await clr(); await mock('drv=1'); await sleep(800); s = await strip(page);
  ok(s.big === 'Another phone is driving' && s.cls === 'warn', T + 'C6: another phone driving: the strip says so (not green Ready)', JSON.stringify(s));
  await snap('otherphone'); await mock('drv=0'); await sleep(800);
  // C11: the module restarted (new random STOP count): not "STOP was pressed."
  await mock('halt=23456&boot=2'); await sleep(800); s = await strip(page);   // review 2: a restart also gives a new "boot"
  ok(s.big === "The car's Wi-Fi restarted. Press again.", T + 'C11: module restart is not reported as a STOP', s.big);
  await sleep(4200); await mock('halt=23457'); await sleep(800); s = await strip(page);
  ok(s.big === 'STOP was pressed.', T + 'C11: a real STOP from another phone still says STOP was pressed.', s.big);
  await sleep(2600);
  // review 2 fix R11: the module's "boot" number decides, not the size of the jump
  await mock('halt=23500'); await sleep(800); s = await strip(page);   // 43 STOPs while this page was hidden (same boot)
  ok(s.big === 'STOP was pressed.', T + 'R11: a jump of more than 20 STOPs with the same "boot": STOP was pressed., not "restarted"', s.big);
  await sleep(2600); await mock('halt=23501&boot=3'); await sleep(800); s = await strip(page);   // restarted, new count happens to be +1
  ok(s.big === "The car's Wi-Fi restarted. Press again.", T + 'R11: a new "boot" is a restart even when the count moved by 1', s.big);
  await sleep(4200); await mock('noBoot=1&halt=9'); await sleep(800); s = await strip(page);   // a module without "boot": the old jump rule
  ok(s.big === "The car's Wi-Fi restarted. Press again.", T + 'R11: module without "boot": a big jump still counts as a restart (fallback)', s.big);
  await sleep(4200); await mock('halt=10'); await sleep(800); s = await strip(page);
  ok(s.big === 'STOP was pressed.', T + 'R11: module without "boot": +1 is still a STOP', s.big);
  await mock('noBoot=0'); await sleep(2600);
  // C15: "Car connected" is on screen when ready
  s = await strip(page); ok(/^Car connected\./.test(s.sub) && s.cls === 'ok', T + 'C15: "Car connected" shown in the ready state', JSON.stringify(s));
  // C16: the live region is not rewritten while nothing changes
  const muts = await page.evaluate(() => new Promise(res => { let n = 0; const o = new MutationObserver(l => { n += l.length; }); o.observe(document.getElementById('ban'), { subtree: true, childList: true, characterData: true, attributes: true }); setTimeout(() => { o.disconnect(); res(n); }, 2500); }));
  ok(muts === 0, T + 'C16: the strip (role=status) is not rewritten while nothing changes (2.5 s, 5 statuses)', String(muts));
  // C14: every strip text fits (two lines of sub-line under a one-line title, or one under two)
  const fits = await page.evaluate(([texts]) => { const b = document.getElementById('big'), t = document.getElementById('statusText'), ob = b.textContent, ot = t.textContent, bad = [];
    for (const [big, sub] of texts) { b.textContent = big; t.textContent = sub; if (b.scrollHeight > b.clientHeight + 1 || t.scrollHeight > t.clientHeight + 1 || b.getBoundingClientRect().bottom > document.getElementById('ban').getBoundingClientRect().bottom || t.getBoundingClientRect().bottom > document.getElementById('ban').getBoundingClientRect().bottom - 1) bad.push(big + ' / ' + sub); }
    b.textContent = ob; t.textContent = ot; return bad; }, [[['No car', 'No connection to the car. Is it switched on?'], ['No car', 'The car is not answering. Is it switched on?'], ['Ready', 'Car connected. Hold an arrow to drive. Let go to stop.'],
      ['You are driving', 'Let go to stop.'], ['Following the line', 'Press STOP to end it.'], ['Self-driving', 'Backing up. Press STOP to end it.'], ['Another phone is driving', 'STOP still works.'],
      [GIVE_UP, 'No connection to the car'], [NOT_SURE, 'The car is not answering'], ['STOP was pressed. Let go, then press again.', 'Car connected'], ['Follow line did not start. Tap again.', 'Car connected'],
      ["The car's Wi-Fi restarted. Press again.", 'Car connected'], ['This car has no Follow line yet.', 'Car connected'], ['Battery too low to follow a line (needs 6.8 V).', 'Car connected'],
      ['Battery too low for self-driving (needs 6.8 V).', 'Car connected'], ['Looking for the car…', 'Connected, waiting for readings']].concat(WHY.slice(1).map(x => [x, 'Car connected']))]);
  ok(fits.length === 0, T + 'C14: every strip text fits the strip, nothing cut off', fits.join(' | '));
  const pm = await page.evaluate(() => { const e = document.getElementById('photoMsg'), o = e.textContent, bad = []; for (const t of ['The camera could not take a photo. Try again.', 'The photo did not arrive. Take another.', 'No photo came back. Try again.', 'Say cheese…']) { e.textContent = t; if (e.scrollHeight > e.clientHeight + 1) bad.push(t); } e.textContent = o; return bad; });
  ok(pm.length === 0, T + 'C14: every photo message fits', pm.join(' | '));
  // nothing moved in any of these states
  const moved = [];
  for (const n of Object.keys(snaps)) snaps[n].forEach((b, i) => { if (b !== snaps.idle[i] && !/svg|use|path|SPAN#$|B#big|SPAN#statusText|^2 DIV#,/i.test(b)) moved.push(n + ': ' + snaps.idle[i] + ' -> ' + b); });
  ok(moved.length === 0, T + 'no element moves or resizes between ' + Object.keys(snaps).join(', '), moved.slice(0, 6).join(' | '));
  await ctx.close();
}

// ---- Review 2 fixes (6 Dec 2026): STOP with any request in flight (R1, R3, R19), old modules (R7), restart (R8) ----
const ONLY = process.env.ONLY;
const STOP_MS = 100;   // /stop must reach the mock this soon after the press (the old page took about 300 ms behind a setting)
// press the STOP bar inside the page; returns the press time (the page and the mock share this computer's clock)
const press = page => page.evaluate(() => { const t = Date.now(); document.getElementById('stop2').dispatchEvent(new PointerEvent('pointerdown', { bubbles: true, cancelable: true })); return t; });
const tlogSince = async tp => (await mock('')).tlog.filter(e => e[0] >= tp - 2);
const stopDelay = async tp => { const e = (await tlogSince(tp)).find(x => /^\/stop/.test(x[1])); return e ? e[0] - tp : -1; };
const seen = async (re, ms) => { for (let i = 0; i < ms / 20; i++) { if ((await mock('')).tlog.some(e => re.test(e[1]))) return true; await sleep(20); } return false; };
async function review2(browser, w, h) {
  const T = `[${w}x${h} review 2] `;
  const { ctx, page } = await open(browser, '/merged', w, h);
  const mid = async sel => { const b = await page.locator(sel).first().boundingBox(); return [b.x + b.width / 2, b.y + b.height / 2]; };
  const clr = async () => { await mock('clearlog=1&line=0&why=0&drv=0&link=1&failOff=0&noL=0&noLineField=0&lineIgnore=0&denyGo=0&lineResult=0&age=120&gDelay=0&cDelay=0&bDelay=0&dDelay=0&sDelay=0&photoDelay=0'); await sleep(700); };
  let s, log;
  // R1/R3/R19: STOP pressed while a slow request is in flight. /stop is the very next request, with no added pause,
  // and the request that was cut short is never sent again after it.
  const cases = [
    ['gripper /g', 'gDelay', /^\/g\?/, () => page.evaluate(() => document.getElementById('gripReset').click())],
    ['light /c', 'cDelay', /^\/c\?/, () => page.evaluate(() => document.getElementById('light').click())],
    ['trim /b', 'bDelay', /^\/b\?/, () => page.evaluate(() => { const e = document.getElementById('trim'); e.value = 4; e.dispatchEvent(new Event('input')); e.dispatchEvent(new Event('change')); })],
    ['photo', 'photoDelay', /^\/photo\.jpg/, async () => { await page.evaluate(() => document.getElementById('snap').click()); }],
    ['drive /d (Forward held)', 'dDelay', /^\/d\?a=90&s=25/, async () => { const [x, y] = await mid('[aria-label="Forward"]'); await page.mouse.move(x, y); await page.mouse.down(); }],
    ['status /s', 'sDelay', null, async () => {}],
  ];
  for (const [name, key, re, start] of cases) {
    await clr(); await mock(key + '=' + (key === 'photoDelay' ? 2500 : 700)); await sleep(key === 'sDelay' ? 900 : 100);
    await start();
    const inFlight = re ? await seen(re, 3000) : true; await sleep(120);   // the request has reached the mock and is waiting for its slow answer
    const tp = await press(page); await mock(key + '=0'); await sleep(1600);   // (the request in flight keeps its slow answer; a re-send is answered at once)
    if (key === 'dDelay') await page.mouse.up();
    const after = (await tlogSince(tp)).map(e => e[1].replace(/[?&]n=\d+/, '')), dt = await stopDelay(tp);
    ok(inFlight && after[0] === '/stop' && dt >= 0 && dt < STOP_MS, T + 'R1/R19: STOP with a slow ' + name + ' in flight: /stop is the next request, ' + dt + ' ms after the press (limit ' + STOP_MS + ')', JSON.stringify([inFlight, dt, after.slice(0, 4)]));
    // review 3 F3: a light or trim change cut short goes out again once, after the /stop; anything else cut short is never re-sent
    const again = re ? after.filter(u => re.test(u)).length : 0, keep = key === 'cDelay' || key === 'bDelay';
    if (re && keep) ok(again === 1 && after.findIndex(u => re.test(u)) > after.indexOf('/stop') && after.indexOf('/stop') === 0, T + 'F3/R19: ... and the ' + name + ' cut short is sent again exactly once, only after the /stop', after.join('  '));
    else if (re) ok(again === 0, T + 'R3/R19: ... and the ' + name + ' cut short is not sent again after the STOP', after.join('  '));
    await mock(key + '=0'); await sleep(2600);
  }
  // R7: a module without Follow line, readings not fresh yet (car off or still starting): nothing is sent
  await page.reload(); await sleep(1000); await clr(); await mock('noL=1&age=-1'); await sleep(800);
  await page.evaluate(() => document.getElementById('line').click()); await sleep(500); s = await strip(page); log = await logSince();
  ok(/no Follow line/.test(s.big) && !/\/l\?/.test(log), T + 'R7: module without Follow line, no fresh readings yet: Follow line sends nothing and says so', JSON.stringify([s, log]));
  await clr(); await sleep(3600);
  // R7 (finder's E2): a module without Follow line, readings not fresh yet; tap Follow line twice: no /l at all, no red strip
  await clr(); await mock('noL=1&age=-1'); await sleep(800);
  await page.evaluate(() => document.getElementById('line').click()); await sleep(300); await page.evaluate(() => document.getElementById('line').click()); await sleep(2500);
  s = await strip(page); log = await logSince();
  ok(!/\/l\?/.test(log) && !/Trying/.test(s.big) && s.cls !== 'bad', T + 'R7/E2: old module, no fresh readings, two taps: no /l?on=1, no /l?on=0 retries, no red "Trying to stop"', JSON.stringify([s, log]));
  await clr(); await sleep(4200);
  // R8: the module restarts while a start is waiting and the car still holds an old "line lost": no message for a run that never was
  await page.reload(); await sleep(1000); await clr(); await mock('lrun=4&lineIgnore=1'); await sleep(800);
  await page.evaluate(() => document.getElementById('line').click()); await sleep(900);
  await mock('boot=7&halt=999&lrun=0&line=3&why=5'); await sleep(900); s = await strip(page);
  ok(s.big === "The car's Wi-Fi restarted. Press again.", T + 'R8: module restart while starting: "restarted", not "Line lost"', JSON.stringify(s));
  await sleep(1500); s = await strip(page);
  ok(!/Line lost/.test(s.big), T + 'R8: ... and no "Line lost" afterwards either', JSON.stringify(s));
  await mock('reset=1'); await ctx.close();
}

// C12, C18: the CSS / markup fallbacks are there (they only matter on old browsers, which are not run here)
function statics() {
  const src = require('fs').readFileSync(require('path').join(__dirname, '..', '..', 'robot_wifi', 'page.h'), 'utf8');
  const land = src.slice(src.indexOf('@media (orientation:landscape) and (max-height:520px){'));
  ok(/:root\{--c:56px;--g:8px\}/.test(land) && /@supports\(height:1svh\)\{:root\{--c:clamp\(52px,17svh,76px\)\}\}/.test(land), 'C12: landscape arrow size has a plain fallback; the svh size sits inside @supports');
  ok(!/linePrev/.test(src), 'R14: the unused linePrev is gone from the page');   // review 2
  ok((src.match(/xlink:href="#a"/g) || []).length === 8 && /@supports not \(aspect-ratio:4\/3\)\{#frame\{height:0;padding-top:75%\}\}/.test(src), 'C18: arrows have xlink:href, the photo frame has a fallback before aspect-ratio');
}

(async () => {
  const browser = await pw.chromium.launch();
  const run = n => !ONLY || ONLY.split(',').includes(n);   // review 2: ONLY=review2,extra runs just those blocks (for the pre-fix runs)
  if (run('statics')) statics();
  if (run('parity')) await parity(browser);
  if (run('line')) for (const [w, h] of [[390, 844], [360, 640], [320, 568], [844, 390], [568, 320], [640, 360], [667, 375]]) await line(browser, w, h);   // review: C20 narrow landscape added
  if (run('review2')) for (const [w, h] of [[390, 844], [320, 568], [568, 320]]) await review2(browser, w, h);   // review 2 fixes
  if (run('extra')) for (const [w, h] of [[390, 844], [320, 568], [568, 320]]) await extra(browser, w, h);   // review fixes
  // the known weak point: 360x560
  if (run('line')) { const { ctx, page } = await open(browser, '/merged', 360, 560);
    const lay = await page.evaluate(() => ({ barTop: document.getElementById('bar').getBoundingClientRect().top, modes: document.getElementById('line').getBoundingClientRect().bottom }));
    ok(lay.modes <= lay.barTop, '[360x560] mode buttons fully above the STOP bar', JSON.stringify(lay)); await ctx.close(); }
  await browser.close(); await mock('reset=1');
  console.log('\n' + pass + ' passed, ' + fail + ' failed');
  process.exit(fail ? 1 : 0);
})().catch(e => { console.error(e); process.exit(1); });
