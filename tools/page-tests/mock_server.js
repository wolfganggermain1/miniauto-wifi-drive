// Mock of the miniAuto module's HTTP endpoints, for testing the merged phone page without the car.
// It has /l (follow line) and "line" in the status.
//   node mock_server.js      -> http://127.0.0.1:8793/          the ORIGINAL page: the page as it was before this change, read from
//                                                              git (robot_wifi/page.h at ORIGINAL_REF, default efedec0), or from the
//                                                              page.h file named in ORIGINAL_PAGE_H. Only the parity test needs it.
//                               http://127.0.0.1:8793/merged   the HTML inside robot_wifi/page.h (read on every request)
// The real page sends commands to port 81 of the same host; the test scripts re-route :81 to this port.
// Switches: /mock?link=0 auto=3 denyGo=1 dead=1 mv=6500 reset=1, and new: line=1 (following), lineResult=2|3 (the next
// start ends at once with that code), drop=N (the next N commands get no answer and have no effect).
// Review fixes (6 Dec 2026): status also has "why", "lrun", "drv" (as the fixed module). A start now takes lineDelay ms
// (default 1000) before the car reports it; lineIgnore=1: the car never takes it (old Uno program, or the 2 s rule);
// noL=1: a module without Follow line (/l gives 404, no "line"/"why"/"lrun" in the status); noLineField=1: /l works
// but the status never has "line"; failOff=1: /l?on=0 and /x?on=0 get no answer (and no effect) while /stop still works;
// drv=1: another phone is driving; why=N with line=0..3: how a run ended; setting line=1 counts a run (lrun) as the module does.
// Review 2 (6 Dec 2026): "boot" in the status (noBoot=1: a module without it); a start with lineResult=2|3 now reports
// line=1 for lineCheck ms (default 3000, the car's check) and only then the result, as the car does (R17);
// gDelay / cDelay / bDelay / dDelay / sDelay / photoDelay = N: that request is answered N ms late (a slow request in flight);
// tlog = [arrival time in ms, url] of every request but /s (for timing STOP), cleared with clearlog=1 or reset=1.
const http = require('http'), fs = require('fs'), path = require('path');
const PORT = +process.env.PORT || 8793;
const REPO = path.join(__dirname, '..', '..');   // the repository: this file lives in tools/page-tests/
const fresh = () => ({ mm: 234, mv: 7420, brake: 0, auto: 0, age: 120, link: 1, max: 40, maxturn: 40, avoid: 1,
  trim: 0, photo: 0, fails: 0, snap: 0, halt: 1, denyGo: 0, dead: 0, line: 0, lineResult: 0, drop: 0, log: [],
  why: 0, lrun: 0, drv: 0, lineDelay: 1000, lineIgnore: 0, noL: 0, noLineField: 0, failOff: 0,
  boot: 1, noBoot: 0, lineCheck: 3000, gDelay: 0, cDelay: 0, bDelay: 0, dDelay: 0, sDelay: 0, photoDelay: 0, tlog: [] });
let st = fresh(), lineTimer = null, startTimer = null;
const cancelStart = () => clearTimeout(startTimer);   // a stop of any kind drops a start the car has not taken yet
const JPG = path.join(__dirname, 'mock_photo.jpg');
const inside = s => s.slice(s.indexOf('R"PAGE(') + 7, s.lastIndexOf(')PAGE"'));   // the HTML inside the C string
function mergedHtml() {
  return inside(fs.readFileSync(path.join(REPO, 'robot_wifi', 'page.h'), 'utf8'));
}
function originalHtml() {   // the page before this change
  if (process.env.ORIGINAL_PAGE_H) return inside(fs.readFileSync(process.env.ORIGINAL_PAGE_H, 'utf8'));
  return inside(require('child_process').execFileSync('git', ['show', (process.env.ORIGINAL_REF || 'efedec0') + ':robot_wifi/page.h'],
    { cwd: REPO, encoding: 'utf8', maxBuffer: 1 << 22 }));
}
function status(res, deny) {
  const j = { mm: st.mm, mv: st.mv, brake: st.brake, auto: st.auto, age: st.link ? st.age : 9000, link: st.link,
    max: st.max, maxturn: st.maxturn, avoid: st.avoid, trim: st.trim, photo: st.photo, fails: st.fails,
    snap: st.snap, halt: st.halt, deny: deny || 0, line: st.link ? st.line : 0, why: st.link ? st.why : 0, lrun: st.lrun, drv: st.drv, boot: st.boot };
  if (st.noL || st.noLineField) { delete j.line; delete j.why; delete j.lrun; }
  if (st.noL || st.noBoot) delete j.boot;   // review 2: an older module has no "boot"
  res.writeHead(200, { 'Content-Type': 'application/json', 'Cache-Control': 'no-store', 'Access-Control-Allow-Origin': '*' });
  res.end(JSON.stringify(j));
}
function handle(req, res) {
  const u = new URL(req.url, 'http://x'), q = u.searchParams, p = u.pathname;
  const html = b => { res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8', 'Cache-Control': 'no-store' }); res.end(b); };
  if (p === '/') { try { return html(originalHtml()); } catch (e) { res.writeHead(500); return res.end('The original page could not be read: see the README (ORIGINAL_REF, ORIGINAL_PAGE_H).'); } }
  if (p === '/merged') return html(mergedHtml());
  if (p === '/mock') {
    if (q.get('reset')) { st = fresh(); clearTimeout(lineTimer); cancelStart(); }
    if (q.get('clearlog')) { st.log = []; st.tlog = []; }   // review: empty the log but keep the STOP count
    const was = st.line;
    for (const [k, v] of q) if (k in st && k !== 'log' && k !== 'tlog') st[k] = +v;
    if (q.has('line') && st.line === 1 && was !== 1) st.lrun++;   // the module counts each change of the code to 1
    res.writeHead(200, { 'Content-Type': 'application/json', 'Access-Control-Allow-Origin': '*' });
    return res.end(JSON.stringify(st));
  }
  if (p !== '/s') { st.tlog.push([Date.now(), req.url]); if (st.tlog.length > 400) st.tlog.shift(); }   // review 2: arrival times
  if (p === '/photo.jpg') {
    if (!fs.existsSync(JPG)) { res.writeHead(404); return res.end(); }
    const send = () => { res.writeHead(200, { 'Content-Type': 'image/jpeg', 'Cache-Control': 'no-store' }); res.end(fs.readFileSync(JPG)); };
    return st.photoDelay ? setTimeout(send, st.photoDelay) : send();
  }
  if (st.dead) { req.socket.destroy(); return; }              // the car's Wi-Fi is gone
  if (p !== '/s') st.log.push(req.url);
  if (st.log.length > 400) st.log.shift();
  if (p !== '/s' && st.drop > 0) { st.drop--; req.socket.destroy(); return; }   // this command is lost
  if (st.failOff && (p === '/l' || p === '/x') && !+q.get('on')) { req.socket.destroy(); return; }   // these stops keep failing
  if (st.noL && p === '/l') { res.writeHead(404); return res.end(); }   // an older module: no such page (and no CORS header)
  const go = () => !st.link ? 3 : st.denyGo ? st.denyGo : (q.get('h') !== String(st.halt) ? 2 : 0);
  const moving = +q.get('s') || +q.get('r');
  const slow = { '/g': st.gDelay, '/c': st.cDelay, '/b': st.bDelay, '/d': st.dDelay, '/s': st.sDelay }[p];   // review 2: a slow answer
  if (slow) { const r0 = res; let h = [200]; res = { writeHead: (...a) => { h = a; }, end: b => setTimeout(() => { if (!req.socket.destroyed) { r0.writeHead(...h); r0.end(b); } }, slow) }; }
  switch (p) {
    case '/s': return status(res, 0);
    case '/d': { const d = moving ? go() : 0; if (!d) { st.line = 0; cancelStart(); } return status(res, d); }   // any M command ends follow line
    case '/w': { const d = +q.get('s') ? go() : 0; if (!d) { st.line = 0; cancelStart(); } return status(res, d); }
    case '/stop': st.halt++; st.auto = 0; st.line = 0; cancelStart(); return status(res, 0);
    case '/x': {
      if (!+q.get('on')) { st.auto = 0; st.line = 0; cancelStart(); return status(res, 0); }   // X|0 ends follow line too
      const d = go(); if (!d) { st.line = 0; st.auto = 2; setTimeout(() => { if (st.auto === 2) st.auto = 3; }, 1500); }
      return status(res, d);
    }
    case '/l': {                                               // follow line, same rules as /x
      if (!+q.get('on')) { st.line = 0; cancelStart(); return status(res, 0); }
      const d = go();
      if (!d && !st.lineIgnore) {                              // the car takes it lineDelay ms later (or never, lineIgnore=1)
        cancelStart();
        startTimer = setTimeout(() => {
          st.auto = 0;                                         // the car ends self-driving first
          clearTimeout(lineTimer); st.lrun++;
          st.line = 1; st.why = 0;                             // review 2 (R17): the car reports 1 during its 3 s check, refused or not
          if (st.lineResult) lineTimer = setTimeout(() => {     // then the result (unless something stopped it meanwhile)
            if (st.line !== 1) return;
            st.line = st.lineResult; st.why = st.lineResult === 2 ? 4 : 5; lineTimer = setTimeout(() => { if (st.line >= 2) { st.line = 0; st.why = 0; } }, 5000);
          }, st.lineCheck);
        }, st.lineDelay);
      }
      return status(res, d);
    }
    case '/a': if (!st.link) return status(res, 3); st.avoid = +q.get('on') ? 1 : 0; return status(res, 0);
    case '/c': case '/g': return status(res, st.link ? 0 : 3);
    case '/b': if (!st.link) return status(res, 3); st.trim = +q.get('b'); return status(res, 0);
    case '/snap': setTimeout(() => { st.photo++; }, 600); return status(res, 0);
  }
  res.writeHead(404); res.end();
}
http.createServer(handle).listen(PORT, '127.0.0.1', () => console.log('mock on http://127.0.0.1:' + PORT));
