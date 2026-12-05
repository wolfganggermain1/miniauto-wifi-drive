// The drive page the module serves at http://192.168.4.1
// One file, no outside links: the car's Wi-Fi has no internet.
// 5 Dec 2026: controls everything the Mac panel did (avoid brake, light, gripper, photo,
// wheel test, straight-line trim) as well as driving and self-driving.
// After the skool review of 5 Dec 2026: the red STOP is repeated until the module has
// answered it and latches for every phone; a swipe to scroll never drives; the layout cannot jump.
#pragma once

static const char PAGE[] = R"PAGE(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>miniAuto</title>
<style>
:root{--bg:#0c1228;--panel:#172043;--line:#2a3566;--ink:#eef2ff;--muted:#9aa6d1;--go:#2e9d5b;--stop:#d64545;--accent:#3d7bff;--warn:#e0a526}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;min-height:100%;background:var(--bg);color:var(--ink);font:16px/1.35 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;overscroll-behavior:none;-webkit-user-select:none;user-select:none;-webkit-touch-callout:none;touch-action:pan-y}
main{max-width:440px;margin:0 auto;padding:12px 16px 28px}
header{display:flex;align-items:center;justify-content:space-between;gap:12px;height:32px}
h1{font-size:20px;margin:0;font-weight:700}
#status{display:flex;align-items:center;gap:8px;font-size:14px;color:var(--muted);min-width:0}
#statusText{white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#dot{width:12px;height:12px;border-radius:50%;background:var(--warn);flex:none}
#dot.ok{background:var(--go)}#dot.bad{background:var(--stop)}
#note{color:var(--warn);font-size:14px;height:22px;line-height:22px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;margin:2px 0 6px}
.read{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px;margin-bottom:12px}
.read div{background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:8px 10px;height:58px;min-width:0}
.read small{display:block;color:var(--muted);font-size:12px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.read b{display:block;font-size:17px;font-weight:700;font-variant-numeric:tabular-nums;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.read b.low{color:var(--warn)}
.pad{display:grid;grid-template-columns:repeat(3,1fr);gap:10px}
button{font:inherit;color:var(--ink);background:var(--panel);border:1px solid var(--line);border-radius:16px;padding:0;cursor:pointer;touch-action:manipulation}
button.hold{touch-action:none}
button:disabled,input:disabled{opacity:.45}
.pad button{aspect-ratio:1;display:flex;align-items:center;justify-content:center}
.pad svg{width:44%;height:44%;fill:var(--ink)}
button.on{background:var(--accent);border-color:var(--accent)}
#stop{background:var(--stop);border-color:var(--stop);font-weight:800;font-size:20px;letter-spacing:1px;touch-action:none}
.two{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin-top:10px}
.three{display:grid;grid-template-columns:1fr 1fr 1fr;gap:10px}
.two button,.three button,.wide{min-height:60px;font-size:17px;font-weight:600}
.wide{width:100%}
.box{margin-top:10px;background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:10px 12px}
.box label,.box .lab{display:flex;justify-content:space-between;font-size:14px;color:var(--muted);margin-bottom:6px}
.box input[type=range]{width:100%;height:36px;accent-color:var(--accent);touch-action:pan-y}
.box button{background:var(--bg)}
.box button.on{background:var(--accent)}
#autoOn{background:var(--go);border-color:var(--go)}
#autoOff{border-color:var(--stop);border-width:2px}
.sw b{display:block;font-size:14px;font-weight:600;color:var(--muted)}
.sw.is b{color:var(--ink)}
.sw.is{background:var(--accent);border-color:var(--accent)}
#hue{background:linear-gradient(90deg,#f00,#ff0,#0f0,#0ff,#00f,#f0f,#f00);border-radius:8px;-webkit-appearance:none;appearance:none;height:28px}
#hue::-webkit-slider-thumb{-webkit-appearance:none;width:22px;height:34px;border-radius:6px;background:#fff;border:2px solid #111}
#hue::-moz-range-thumb{width:22px;height:34px;border-radius:6px;background:#fff;border:2px solid #111}
#shot{display:none;width:100%;border-radius:10px;margin-top:10px}
#photoMsg{color:var(--muted);font-size:14px;min-height:20px;margin-top:8px}
details{margin-top:10px;background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:10px 12px}
summary{font-weight:600;cursor:pointer;padding:6px 0}
.wheels{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin:8px 0 14px}
.wheels div{border:1px solid var(--line);border-radius:12px;padding:8px;text-align:center;font-size:14px;color:var(--muted)}
.wheels button{display:block;width:100%;min-height:46px;margin-top:6px;font-size:15px;font-weight:600;background:var(--bg)}
.wheels button.on{background:var(--accent)}
p.hint{color:var(--muted);font-size:13px;margin:10px 2px 0}
</style>
</head>
<body>
<main>
<header>
  <h1>miniAuto</h1>
  <div id="status"><span id="statusText">Looking for the car…</span><span id="dot"></span></div>
</header>
<div id="note" role="status"></div>

<section class="read">
  <div><small>Distance</small><b id="dist">–</b></div>
  <div><small>Battery</small><b id="batt">–</b></div>
  <div><small>Mode</small><b id="mode">–</b></div>
</section>

<section class="pad" id="pad">
  <button class="d hold" data-a="135" aria-label="Forward left"><svg viewBox="0 0 24 24" style="transform:rotate(-45deg)"><path d="M12 2l8 9h-5v11H9V11H4z"/></svg></button>
  <button class="d hold" data-a="90" aria-label="Forward"><svg viewBox="0 0 24 24"><path d="M12 2l8 9h-5v11H9V11H4z"/></svg></button>
  <button class="d hold" data-a="45" aria-label="Forward right"><svg viewBox="0 0 24 24" style="transform:rotate(45deg)"><path d="M12 2l8 9h-5v11H9V11H4z"/></svg></button>
  <button class="d hold" data-a="180" aria-label="Slide left"><svg viewBox="0 0 24 24" style="transform:rotate(-90deg)"><path d="M12 2l8 9h-5v11H9V11H4z"/></svg></button>
  <button id="stop" aria-label="Stop">STOP</button>
  <button class="d hold" data-a="0" aria-label="Slide right"><svg viewBox="0 0 24 24" style="transform:rotate(90deg)"><path d="M12 2l8 9h-5v11H9V11H4z"/></svg></button>
  <button class="d hold" data-a="225" aria-label="Back left"><svg viewBox="0 0 24 24" style="transform:rotate(-135deg)"><path d="M12 2l8 9h-5v11H9V11H4z"/></svg></button>
  <button class="d hold" data-a="270" aria-label="Back"><svg viewBox="0 0 24 24" style="transform:rotate(180deg)"><path d="M12 2l8 9h-5v11H9V11H4z"/></svg></button>
  <button class="d hold" data-a="315" aria-label="Back right"><svg viewBox="0 0 24 24" style="transform:rotate(135deg)"><path d="M12 2l8 9h-5v11H9V11H4z"/></svg></button>
</section>

<section class="two">
  <button class="d hold" data-r="1">↺ Turn left</button>
  <button class="d hold" data-r="-1">Turn right ↻</button>
</section>

<section class="box">
  <label for="speed"><span>Speed</span><span id="speedText">25 %</span></label>
  <input id="speed" type="range" min="15" max="40" step="5" value="25">
</section>

<section class="two">
  <button id="autoOn">Start self-driving</button>
  <button id="autoOff">Stop self-driving</button>
</section>

<section class="two">
  <button id="avoid" class="sw" aria-pressed="false" disabled>Avoid brake <b>–</b></button>
  <button id="light" class="sw" aria-pressed="false">Light <b>Off</b></button>
</section>

<section class="box">
  <label for="hue"><span>Light colour</span><span>works when the light is on</span></label>
  <input id="hue" type="range" min="0" max="359" value="200">
</section>

<section class="box">
  <div class="lab"><span>Gripper</span><span id="gripVal">0</span></div>
  <div class="three">
    <button id="gripClose" class="hold">Close</button>
    <button id="gripReset">Centre</button>
    <button id="gripOpen" class="hold">Open</button>
  </div>
</section>

<section class="box">
  <button id="snap" class="wide">Take a photo</button>
  <div id="photoMsg"></div>
  <img id="shot" alt="Photo from the car's camera">
</section>

<details>
  <summary>Set-up: wheel test and straight line</summary>
  <p class="hint">Wheel test: lift the car so the wheels are in the air (the avoid brake does not work here). Hold a button and only that one wheel should turn, the way the button says. It uses the Speed set above.</p>
  <div class="wheels">
    <div>Front left (M1)<button class="w hold" data-i="0" data-s="1">Forward</button><button class="w hold" data-i="0" data-s="-1">Back</button></div>
    <div>Front right (M3)<button class="w hold" data-i="2" data-s="1">Forward</button><button class="w hold" data-i="2" data-s="-1">Back</button></div>
    <div>Back left (M2)<button class="w hold" data-i="1" data-s="1">Forward</button><button class="w hold" data-i="1" data-s="-1">Back</button></div>
    <div>Back right (M4)<button class="w hold" data-i="3" data-s="1">Forward</button><button class="w hold" data-i="3" data-s="-1">Back</button></div>
  </div>
  <div class="box" style="margin-top:0">
    <label for="trim"><span>Drive straight</span><span id="trimVal">–</span></label>
    <input id="trim" type="range" min="-30" max="30" step="1" value="0" disabled>
  </div>
  <p class="hint">Curves left when driving forward? Slide right. Curves right? Slide left. The car remembers it.</p>
</details>

<p class="hint">Hold a button to drive. Let go and the car stops. Self-driving beeps three times before it moves; started here, it stops if this page is closed or the phone goes away.</p>
</main>

<script>
(function () {
  var TICK = 150;                 // a held button repeats its command this often (ms)
  var HOLD_MS = 90, SWIPE_PX = 14, OFF_PX = 28;  // a press counts after 90 ms without sliding; sliding off lets go
  var STOP = '/d?a=90&s=0&r=0';
  // Commands and status go to the module's control port (81), which has its own task there:
  // a slow page or photo download on another phone cannot hold them up. The photo itself comes from port 80.
  var API = location.hostname ? location.protocol + '//' + location.hostname + ':81' : '';
  var held = null;                // {go: function -> path, stop: path, h: STOP count when the press began}
  var active = null;              // the button being held
  var stops = 0, stopPath = STOP; // stop commands still to send after a release
  var urgent = [];                // '/stop' and '/x?on=0': repeated until the module has answered them
  var urgentTries = 0;
  var todo = [];                  // other one-off requests (start self-driving, avoid brake, photo)
  var want = { c: null, g: null, b: null };  // newest light, gripper and trim to send: the latest value wins
  var lastStatus = -1000, wake = null, fails = 0, maxTurn = 40, halt = 0, lastMv = -1;
  var cancels = [];               // one "forget the press that has not counted yet" function per hold button
  var seq = Date.now();           // every command carries a rising number; the car drops one that arrives late
  var avoid = -1, avoidHold = 0, lightOn = false, grip = 0, trimTouched = false, trimTimer = null;
  var photoCount = -1, photoFails = -1, photoWait = null, photoReady = null, shotUrl = null;
  var idle = null;                // the request in flight if it is only a status or photo fetch: {ctl, cut}; safe to cut short
  var noteTimer = null;
  var MODES = ['Ready', 'Hand seen', 'Starting', 'Self-drive', 'Backing up', 'Turning'];
  function $(id) { return document.getElementById(id); }
  function num(path) { return path + (path.indexOf('?') < 0 ? '?' : '&') + 'n=' + (++seq); }

  function sleep(ms) {
    return new Promise(function (res) {
      var t = setTimeout(done, ms);
      function done() { clearTimeout(t); wake = null; res(); }
      wake = done;
    });
  }
  // Something needs sending now: end the pause, and cut short a status or photo fetch that is in the way.
  function kick() { if (wake) wake(); if (idle) { idle.cut = true; idle.ctl.abort(); } }

  function setStatus(text, cls) { $('statusText').textContent = text; $('dot').className = cls; }
  function note(text, ms) {
    $('note').textContent = text;
    clearTimeout(noteTimer);
    if (ms) noteTimer = setTimeout(function () { $('note').textContent = ''; }, ms);
  }
  function sw(id, on, text) {
    var el = $(id);
    el.classList.toggle('is', on); el.setAttribute('aria-pressed', on ? 'true' : 'false');
    el.querySelector('b').textContent = text;
  }
  function blank() {              // no readings: never leave old numbers on the screen
    $('dist').textContent = '–'; $('mode').textContent = '–';
    $('batt').textContent = '–'; $('batt').className = '';
  }
  function letGoLocally() {       // the car will not obey this press any more: drop it without sending anything
    held = null;
    if (active) { active.classList.remove('on'); active = null; }
  }

  function show(j, kind) {
    fails = 0;
    var fresh = j.age >= 0 && j.age < 1500;
    if (!j.link) setStatus('The car is not answering', 'bad');
    else if (j.age < 0) setStatus('Connected, waiting for readings', '');
    else if (!fresh) setStatus('No readings from the car', 'bad');
    else setStatus('Car connected', 'ok');
    if (!fresh) blank();
    else {
      $('dist').textContent = j.mm > 0 && j.mm < 4000 ? Math.round(j.mm / 10) + ' cm' : '–';
      var b = $('batt');
      if (j.mv < 3000) { b.textContent = 'Off'; b.className = 'low'; }
      else { b.textContent = (j.mv / 1000).toFixed(1) + ' V'; b.className = j.mv < 6800 ? 'low' : ''; }
      $('mode').textContent = j.brake ? 'Braking' : (j.auto >= 0 && j.auto < MODES.length ? MODES[j.auto] : '–');
    }
    if (j.max && +$('speed').max !== j.max) { $('speed').max = j.max; speedText(); }
    if (j.maxturn) maxTurn = j.maxturn;
    if (j.halt) halt = j.halt;
    lastMv = fresh ? j.mv : -1;

    // The car refused this phone's last command: say why. A refused press is dropped, so
    // nothing starts later by itself; the button has to be pressed again.
    if (j.deny) {
      if (kind === 'go') letGoLocally();
      if (j.deny === 2) note('STOP was pressed. Let go, then press again.', 4000);
      else if (j.deny === 1) note('Another phone is driving.', 3000);
      else if (j.deny === 3) note('The car is not answering.', 3000);
      else if (kind === 'go') note('Let go, then press again.', 3000);
    }

    if (fresh && j.avoid >= 0 && Date.now() > avoidHold) {
      avoid = j.avoid; $('avoid').disabled = false;
      sw('avoid', avoid === 1, avoid === 1 ? 'On' : 'Off');
    }
    if (fresh && j.trim !== undefined && j.trim !== 99) {
      $('trim').disabled = false;
      if (!trimTouched) { $('trim').value = j.trim; $('trimVal').textContent = j.trim; }
    }
    if (j.photo !== undefined) {
      if (photoWait) {
        if (j.photo !== photoWait.count) { photoReady = j.photo; photoWait = null; }
        else if (j.fails !== photoWait.fails) { $('photoMsg').textContent = 'The camera could not take a photo. Try again.'; photoWait = null; }
      }
      photoCount = j.photo; photoFails = j.fails;
    }
  }

  // One request. kind 'idle' = a status fetch, which a button press may cut short.
  function call(path, kind) {
    var ctl = new AbortController();
    var rec = { ctl: ctl, cut: false };
    var t = setTimeout(function () { ctl.abort(); }, 700);
    if (kind === 'idle') idle = rec;
    return fetch(API + path, { signal: ctl.signal, cache: 'no-store' })
      .then(function (r) { if (!r.ok) throw new Error('bad'); return r.json(); })
      .then(function (j) { show(j, kind); return true; })
      .catch(function () {
        if (!rec.cut && ++fails >= 2) { setStatus('No connection to the car', 'bad'); blank(); }  // cut short on purpose is not a failure
        return false;
      })
      .finally(function () { clearTimeout(t); if (idle === rec) idle = null; });
  }

  // The photo is fetched here, inside the pump, so it can never run beside a drive or stop request.
  function getPhoto(count) {
    var ctl = new AbortController();
    var rec = { ctl: ctl, cut: false };
    var t = setTimeout(function () { ctl.abort(); }, 4000);
    idle = rec;
    return fetch('/photo.jpg?c=' + count, { signal: ctl.signal, cache: 'no-store' })
      .then(function (r) { if (!r.ok) throw new Error('bad'); return r.blob(); })
      .then(function (b) {
        if (shotUrl) URL.revokeObjectURL(shotUrl);
        shotUrl = URL.createObjectURL(b);
        $('shot').src = shotUrl; $('shot').style.display = 'block'; $('photoMsg').textContent = '';
      })
      .catch(function () { $('photoMsg').textContent = 'The photo did not arrive. Take another.'; })
      .finally(function () { clearTimeout(t); if (idle === rec) idle = null; });
  }

  function setting(only) {        // send one waiting setting (or only the one named); if it fails, keep it for another try
    var k = only || (want.c !== null ? 'c' : want.g !== null ? 'g' : want.b !== null ? 'b' : null);
    if (!k || want[k] === null) return Promise.resolve(true);
    var v = want[k]; want[k] = null;
    var path = k === 'c' ? v : (k === 'g' ? '/g?o=' + v : '/b?b=' + v);
    return call(path).then(function (ok) { if (!ok && want[k] === null) want[k] = v; return ok; });
  }
  function anySetting() { return want.c !== null || want.g !== null || want.b !== null; }

  // One request at a time, for ever: requests can never pile up behind each other.
  // Order: stops that must arrive, the held button, stops after a release, one-offs, settings, photo, status.
  async function pump() {
    for (;;) {
      var t0 = performance.now(), wait = 60;
      try {
        if (urgent.length) {
          if (await call(num(urgent[0]))) { urgent.shift(); urgentTries = 0; wait = 0; }
          else if (++urgentTries >= 60) { urgent.shift(); urgentTries = 0; note('Could not reach the car. Use the switch on the car.'); }
          else { note('Trying to stop the car…', 2000); wait = 120; }
        } else if (held) {
          await call(num(held.go() + '&h=' + held.h), 'go');
          if (held && want.g !== null) await setting('g');   // the gripper may be worked while driving
          wait = held ? TICK - (performance.now() - t0) : 0;
        } else if (stops > 0) {
          stops--;
          await call(num(stopPath));
          wait = 40;
        } else if (todo.length) {
          await call(num(todo.shift())); wait = 0;
        } else if (anySetting()) {
          if (!(await setting())) wait = 300;
        } else if (photoReady !== null) {
          var c = photoReady; photoReady = null;
          await getPhoto(c); wait = 0;
        } else if (!document.hidden && t0 - lastStatus >= 500) {
          lastStatus = t0;
          await call('/s', 'idle');
          if (photoWait && Date.now() - photoWait.t > 12000) { $('photoMsg').textContent = 'No photo came back. Try again.'; photoWait = null; }
          if (held || urgent.length || stops) wait = 0;   // a button was pressed meanwhile: do not pause first
        }
      } catch (e) { wait = 200; }   // whatever went wrong, the pump keeps running
      if (wait > 0) await sleep(wait);
    }
  }

  // ---- hold-to-move buttons: driving, turning and the wheel test ----
  function noStart() { todo = todo.filter(function (p) { return p.indexOf('/x?on=1') !== 0; }); }
  function start(el, cmd, h) {
    if (!h) { note('Connecting to the car…', 2000); return; }   // no answer from the car yet
    if (active) active.classList.remove('on');
    cmd.h = h;                    // the STOP count when the finger landed, not when the press began to count
    held = cmd; active = el; el.classList.add('on');
    noStart();                    // driving by hand takes over: a "start self-driving" still waiting is dropped
    kick();
  }
  function cancelPresses() { cancels.forEach(function (f) { f(); }); }
  function release(el) {
    if (!held || (el && el !== active)) return;
    stopPath = held.stop; held = null; stops = 3;
    if (active) { active.classList.remove('on'); active = null; }
    kick();
  }
  function holdButton(el, makeCmd) {
    var pend = null;              // a finger is down but the press does not count yet
    function cancel() { if (pend) { clearTimeout(pend.timer); pend = null; } }
    cancels.push(cancel);
    el.addEventListener('pointerdown', function (ev) {
      ev.preventDefault();
      try { el.setPointerCapture(ev.pointerId); } catch (e) {}
      cancel();
      var h = halt;               // remembered now: a STOP pressed during the short wait must still win
      pend = { x: ev.clientX, y: ev.clientY, timer: setTimeout(function () { pend = null; start(el, makeCmd(), h); }, HOLD_MS) };
    });
    el.addEventListener('pointermove', function (ev) {
      if (pend) {                 // sliding straight away is a swipe (trying to scroll), not a press
        if (Math.abs(ev.clientX - pend.x) > SWIPE_PX || Math.abs(ev.clientY - pend.y) > SWIPE_PX) cancel();
      } else if (active === el) { // sliding off the button lets go
        var r = el.getBoundingClientRect();
        if (ev.clientX < r.left - OFF_PX || ev.clientX > r.right + OFF_PX || ev.clientY < r.top - OFF_PX || ev.clientY > r.bottom + OFF_PX) release(el);
      }
    });
    el.addEventListener('pointerup', function () {
      if (pend) note('Hold the button to drive.', 2000);   // too short a tap to count
      cancel(); release(el);
    });
    ['pointercancel', 'lostpointercapture'].forEach(function (n) {
      el.addEventListener(n, function () { cancel(); release(el); });
    });
    el.addEventListener('contextmenu', function (ev) { ev.preventDefault(); });
  }
  Array.prototype.forEach.call(document.querySelectorAll('button.d'), function (el) {
    holdButton(el, function () {
      return {
        go: function () {           // read the Speed slider on every tick
          var s = +$('speed').value;
          return el.dataset.r ? '/d?a=90&s=0&r=' + ((+el.dataset.r) * Math.min(s, maxTurn)) : '/d?a=' + el.dataset.a + '&s=' + s + '&r=0';
        },
        stop: STOP
      };
    });
  });
  Array.prototype.forEach.call(document.querySelectorAll('button.w'), function (el) {
    holdButton(el, function () {
      return {
        go: function () { return '/w?i=' + el.dataset.i + '&s=' + ((+el.dataset.s) * (+$('speed').value)); },
        stop: '/w?i=' + el.dataset.i + '&s=0'
      };
    });
  });

  // ---- the red STOP and self-driving ----
  function addUrgent(path) { if (urgent.indexOf(path) < 0) urgent.push(path); kick(); }
  function stopAll() {            // sent again and again until the module has answered it
    cancelPresses(); letGoLocally(); stops = 0;
    noStart();
    stopGrip(); want.g = null;
    addUrgent('/stop');
  }
  $('stop').addEventListener('pointerdown', function (ev) { ev.preventDefault(); stopAll(); });
  $('stop').addEventListener('click', stopAll);
  $('autoOn').addEventListener('click', function () {
    if (held) { note('Let go of the drive button first.', 3000); return; }
    if (lastMv >= 3000 && lastMv < 6800) { note('Battery too low for self-driving (needs 6.8 V).', 4000); return; }
    noStart();                    // never more than one start waiting
    todo.push('/x?on=1&h=' + halt);
    kick();
  });
  $('autoOff').addEventListener('click', function () {
    noStart();
    addUrgent('/x?on=0');
  });

  // ---- avoid brake and light ----
  $('avoid').addEventListener('click', function () {
    if (avoid < 0) return;
    avoid = avoid === 1 ? 0 : 1; avoidHold = Date.now() + 1200;
    sw('avoid', avoid === 1, avoid === 1 ? 'On' : 'Off');
    todo = todo.filter(function (p) { return p.indexOf('/a?') !== 0; });
    todo.push('/a?on=' + avoid); kick();
  });
  function hueToRgb(h) {
    function f(n) { var k = (n + h / 60) % 6; return Math.round(255 * (1 - Math.max(0, Math.min(k, 4 - k, 1)))); }
    return [f(5), f(3), f(1)];
  }
  function sendLight() {
    var c = hueToRgb(+$('hue').value);
    want.c = '/c?on=' + (lightOn ? 1 : 0) + '&r=' + c[0] + '&g=' + c[1] + '&b=' + c[2];
    kick();
  }
  $('light').addEventListener('click', function () { lightOn = !lightOn; sw('light', lightOn, lightOn ? 'On' : 'Off'); sendLight(); });
  $('hue').addEventListener('change', function () { if (lightOn) sendLight(); });

  // ---- gripper: hold Close or Open to move it step by step ----
  var gripTimers = [];
  function setGrip(v) { grip = Math.max(-90, Math.min(90, v)); $('gripVal').textContent = grip; want.g = grip; kick(); }
  function stopGrip() {
    gripTimers.forEach(function (t) { clearInterval(t.id); t.id = null; t.el.classList.remove('on'); });
  }
  function gripHold(el, step) {
    var t = { id: null, el: el };
    gripTimers.push(t);
    function end() { clearInterval(t.id); t.id = null; el.classList.remove('on'); }
    el.addEventListener('pointerdown', function (ev) {
      ev.preventDefault();
      try { el.setPointerCapture(ev.pointerId); } catch (e) {}
      stopGrip(); el.classList.add('on');
      setGrip(grip + step);
      t.id = setInterval(function () { setGrip(grip + step); }, 120);
    });
    ['pointerup', 'pointercancel', 'lostpointercapture'].forEach(function (n) { el.addEventListener(n, end); });
    el.addEventListener('contextmenu', function (ev) { ev.preventDefault(); });
  }
  gripHold($('gripClose'), -5);
  gripHold($('gripOpen'), 5);
  $('gripReset').addEventListener('click', function () { stopGrip(); setGrip(0); });

  // ---- photo ----
  $('snap').addEventListener('click', function () {
    if (photoWait || photoCount < 0) return;
    photoWait = { count: photoCount, fails: photoFails, t: Date.now() };   // the counts BEFORE this photo
    $('photoMsg').textContent = 'Say cheese…';
    todo.push('/snap'); kick();
  });

  // ---- straight-line trim ----
  $('trim').addEventListener('input', function () { trimTouched = true; clearTimeout(trimTimer); $('trimVal').textContent = $('trim').value; });
  $('trim').addEventListener('change', function () {
    want.b = +$('trim').value; kick();
    clearTimeout(trimTimer);
    trimTimer = setTimeout(function () { trimTouched = false; }, 1500);
  });

  // Leaving the page, locking the phone or switching app lets go of every held button.
  function letGoAll() { cancelPresses(); release(); stopGrip(); }
  window.addEventListener('blur', letGoAll);
  window.addEventListener('pagehide', letGoAll);
  document.addEventListener('visibilitychange', function () { if (document.hidden) letGoAll(); });

  function speedText() { $('speedText').textContent = $('speed').value + ' %'; }
  $('speed').addEventListener('input', speedText);
  speedText();
  pump();
})();
</script>
</body>
</html>
)PAGE";
