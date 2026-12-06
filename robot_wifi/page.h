// The drive page the module serves at http://192.168.4.1
// One file, no outside links: the car's Wi-Fi has no internet.
// 5 Dec 2026: controls everything the Mac panel did (avoid brake, light, gripper, photo,
// wheel test, straight-line trim) as well as driving and self-driving.
// After the skool review of 5 Dec 2026: the red STOP is repeated until the module has
// answered it and latches for every phone; a swipe to scroll never drives; the layout cannot jump.
// MERGED COPY (branch-merged, 5 Dec 2026, not flashed): the layout of the UX review (state strip at the
// top, STOP bar fixed at the bottom, shorter pad, - / + beside the sliders) with the line-follow branch's
// "Follow line" button (edits tagged LINE-FOLLOW) in the middle of the mode row.
// Tap = start, tap again (or either red STOP) = stop; the stop is repeated until the module answers.
#pragma once

static const char PAGE[] = R"PAGE(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>miniAuto</title>
<style>
:root{--bg:#0b1020;--panel:#151d3d;--btn:#1c2a5e;--edge:#6f7fc4;--ink:#fff;--muted:#b9c3e6;--go:#1b7a41;--stop:#c62828;--accent:#1f5fe0;--warn:#f0b429;--auto:#6d3fc4;--line:#0b7285;--c:76px;--g:8px}
/* the arrow buttons' height follows the SMALL viewport (browser bars showing), which never changes while driving */
/* MERGE: on a short screen the gaps between the rows shrink a little (also by the small viewport, so nothing moves while driving) */
@supports(height:1svh){:root{--c:clamp(64px,11.5svh,104px);--g:clamp(5px,1.1svh,8px)}}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;min-height:100%;background:var(--bg);color:var(--ink);font:16px/1.35 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;overscroll-behavior:none;-webkit-user-select:none;user-select:none;-webkit-touch-callout:none;touch-action:pan-y}
main{max-width:440px;margin:0 auto;padding:var(--g) 16px 92px}
#ban{position:sticky;top:0;z-index:2;display:flex;align-items:center;gap:10px;height:60px;padding:0 12px;margin-bottom:var(--g);border-radius:14px;background:var(--panel);border:2px solid var(--edge)}
#ban div{min-width:0;flex:1}
#dot{flex:none;width:34px;height:34px;border-radius:50%;border:2px solid;display:flex;align-items:center;justify-content:center;font-size:18px;font-weight:800}
#dot::before{content:"…"}
#big{display:block;font-size:17px;line-height:20px;font-weight:800;max-height:40px;overflow:hidden}
#statusText{display:block;font-size:13px;line-height:16px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
/* review fix C14: the sub-line may take two lines (a one-line title + two lines, or two + one, fit the 60 px strip) */
#statusText{white-space:normal;display:-webkit-box;-webkit-box-orient:vertical;-webkit-line-clamp:2;max-height:32px}
#ban.ok{background:var(--go);border-color:var(--go)}#ban.ok #dot::before{content:"✓"}
#ban.drive{background:var(--accent);border-color:#fff}#ban.drive #dot::before{content:"▲"}
#ban.auto{background:var(--auto);border-color:#fff}#ban.auto #dot::before{content:"↻"}
#ban.line{background:var(--line);border-color:#fff}#ban.line #dot::before{content:"|"}
#ban.warn{background:var(--warn);border-color:var(--warn);color:#1a1200}#ban.warn #dot::before{content:"!"}
#ban.bad{background:var(--stop);border-color:#fff}#ban.bad #dot::before{content:"✕"}
button{font:inherit;color:var(--ink);background:var(--btn);border:2px solid var(--edge);border-radius:14px;padding:0 4px;cursor:pointer;touch-action:manipulation}
button.hold{touch-action:none}
button:disabled,input:disabled{opacity:.45}
.pad{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}
.pad button{height:var(--c);display:flex;align-items:center;justify-content:center}
.pad svg{width:46px;height:46px;fill:var(--ink)}
button.on{background:var(--accent);border-color:#fff}
.off .d,.off .w{opacity:.5}
.stop{background:var(--stop);border-color:#fff;font-weight:800;font-size:22px;letter-spacing:2px;touch-action:none}
#bar{position:fixed;left:0;right:0;bottom:0;z-index:3;background:var(--bg);border-top:1px solid var(--edge);padding:8px 16px calc(8px + env(safe-area-inset-bottom))}
#bar button{display:block;width:100%;max-width:408px;height:60px;margin:0 auto}
.two,.three,#modes{display:grid;gap:8px;margin-top:var(--g)}
.two{grid-template-columns:1fr 1fr}
.three{grid-template-columns:1fr 1fr 1fr;margin-top:0}
#modes{grid-auto-flow:column;grid-auto-columns:1fr}
.two button,.three button,#modes button,.wide{min-height:56px;font-size:16px;line-height:1.15;font-weight:600}
.wide{width:100%}
.box{margin-top:var(--g);background:var(--panel);border:1px solid var(--edge);border-radius:12px;padding:6px 10px}
.box label,.box .lab{display:flex;justify-content:space-between;font-size:14px;color:var(--muted);margin-bottom:4px}
.box input[type=range]{display:block;width:100%;height:36px;margin:0;accent-color:#7da2ff;touch-action:pan-y}
.step{display:grid;grid-template-columns:48px 1fr 48px;gap:10px;align-items:center}
.step button{height:48px;font-size:28px;font-weight:700;line-height:1}
.step label{margin:0}
#autoOn{background:var(--go)}
#autoOn.run{background:var(--auto);border-color:#fff}
#autoOff.hot{background:#fff;color:#111;border-color:#fff;font-weight:800}
/* LINE-FOLLOW: the middle mode button. Name + state (two lines kept for it), in a box of fixed height, so nothing moves when the state changes */
#modes button{height:56px;padding:0 2px;overflow:hidden}
#line{background:var(--go)}
#line b{height:30px;font-size:13px;line-height:15px;font-weight:600;color:var(--ink)}
#line.is{background:var(--line);border-color:#fff}
@media (max-width:359px){#modes button{font-size:15px}}
.read{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px;margin-top:8px}
.read div{background:var(--panel);border:1px solid var(--edge);border-radius:12px;padding:5px 8px;height:50px;min-width:0}
.read small{display:block;color:var(--muted);font-size:13px;line-height:17px}
.read b{display:block;font-size:16px;line-height:21px;font-variant-numeric:tabular-nums;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.read b.low{color:var(--warn)}
.sw b{display:block;font-size:15px;color:var(--muted)}
.sw.is b{color:var(--ink)}
.sw.is{background:var(--accent);border-color:#fff}
#hue{background:linear-gradient(90deg,#f00,#ff0,#0f0,#0ff,#00f,#f0f,#f00);border-radius:8px;-webkit-appearance:none;appearance:none;height:44px}
#hue::-webkit-slider-thumb{-webkit-appearance:none;width:26px;height:50px;border-radius:6px;background:#fff;border:3px solid #111}
#hue::-moz-range-thumb{width:26px;height:50px;border-radius:6px;background:#fff;border:3px solid #111}
#photoMsg{color:var(--muted);font-size:14px;height:20px;margin-top:6px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#photoMsg{height:38px;line-height:19px;white-space:normal}   /* review fix C14: two lines, fixed height (nothing moves) */
#frame{position:relative;aspect-ratio:4/3;margin-top:4px;border:2px dashed var(--edge);border-radius:10px;display:flex;align-items:center;justify-content:center;color:var(--muted);font-size:14px;overflow:hidden}
@supports not (aspect-ratio:4/3){#frame{height:0;padding-top:75%}}   /* review fix C18: before iOS 15 */
#shot{display:none;position:absolute;left:0;top:0;width:100%;height:100%;object-fit:cover;-webkit-touch-callout:default}
details{margin-top:8px;background:var(--panel);border:1px solid var(--edge);border-radius:12px;padding:0 10px 10px}
summary{font-weight:600;cursor:pointer;padding:15px 0}
.wheels{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin:8px 0 12px}
.wheels div{border:1px solid var(--edge);border-radius:12px;padding:8px;text-align:center;font-size:14px;color:var(--muted)}
.wheels button{display:block;width:100%;min-height:52px;margin-top:8px;font-size:16px;font-weight:600}
p.hint{color:var(--muted);font-size:14px;margin:8px 2px 0}
/* phone on its side: arrows on the left and always on screen, everything else scrolls on the right */
@media (orientation:landscape) and (max-height:520px){
:root{--c:56px;--g:8px}   /* review fix C12: a plain size first; the svh size only where svh works */
@supports(height:1svh){:root{--c:clamp(52px,17svh,76px)}}
main{max-width:none;display:grid;grid-template-columns:minmax(280px,44%) 1fr;column-gap:16px;align-items:start;padding-top:8px;padding-bottom:84px}
main{grid-template-columns:minmax(0,44%) minmax(0,1fr)}   /* review fix C5: no column may push the page wider than the screen (was 613-645 px wide at 568) */
main>*{grid-column:2}
#drv{grid-column:1;grid-row:1/12;position:sticky;top:8px}
#ban+*{margin-top:0}
.two button{min-height:52px}
#bar button{height:52px;max-width:none}
}
@media (orientation:landscape) and (max-height:520px) and (max-width:700px){#modes button{font-size:15px}}   /* review fix C5: narrow landscape */
</style>
</head>
<body>
<svg width="0" height="0" style="position:absolute"><symbol id="a" viewBox="0 0 24 24"><path d="M12 2l8 9h-5v11H9V11H4z"/></symbol></svg>
<main>
<div id="ban" class="wait" role="status"><span id="dot"></span><div><b id="big">Looking for the car…</b><span id="statusText"></span></div></div>

<div id="drv">
<section class="pad" id="pad">
  <button class="d hold" data-a="135" aria-label="Forward left"><svg style="transform:rotate(-45deg)"><use href="#a" xlink:href="#a"/></svg></button>
  <button class="d hold" data-a="90" aria-label="Forward"><svg><use href="#a" xlink:href="#a"/></svg></button>
  <button class="d hold" data-a="45" aria-label="Forward right"><svg style="transform:rotate(45deg)"><use href="#a" xlink:href="#a"/></svg></button>
  <button class="d hold" data-a="180" aria-label="Slide left"><svg style="transform:rotate(-90deg)"><use href="#a" xlink:href="#a"/></svg></button>
  <button id="stop" class="stop" aria-label="Stop">STOP</button>
  <button class="d hold" data-a="0" aria-label="Slide right"><svg style="transform:rotate(90deg)"><use href="#a" xlink:href="#a"/></svg></button>
  <button class="d hold" data-a="225" aria-label="Back left"><svg style="transform:rotate(-135deg)"><use href="#a" xlink:href="#a"/></svg></button>
  <button class="d hold" data-a="270" aria-label="Back"><svg style="transform:rotate(180deg)"><use href="#a" xlink:href="#a"/></svg></button>
  <button class="d hold" data-a="315" aria-label="Back right"><svg style="transform:rotate(135deg)"><use href="#a" xlink:href="#a"/></svg></button>
</section>
<section class="two">
  <button class="d hold" data-r="1">↺ Spin left</button>
  <button class="d hold" data-r="-1">Spin right ↻</button>
</section>
</div>

<section class="box step">
  <button id="slower" aria-label="Slower">−</button>
  <div><label for="speed"><span>Speed</span><span id="speedText">25 %</span></label>
  <input id="speed" type="range" min="15" max="40" step="5" value="25"></div>
  <button id="faster" aria-label="Faster">+</button>
</section>

<!-- The car drives by itself. LINE-FOLLOW: Follow line sits between the two self-driving buttons. -->
<section id="modes">
  <button id="autoOn">Start self-driving</button>
  <button id="line" class="sw" aria-pressed="false">Follow line <b>Tap to start</b></button>
  <button id="autoOff">Stop self-driving</button>
</section>

<section class="read">
  <div><small>Distance</small><b id="dist">–</b></div>
  <div><small>Battery</small><b id="batt">–</b></div>
  <div><small>Mode</small><b id="mode">–</b></div>
</section>

<section class="two">
  <button id="avoid" class="sw" aria-pressed="false" disabled>Brake at walls <b>–</b></button>
  <button id="light" class="sw" aria-pressed="false">Light <b>Off</b></button>
</section>

<section class="box">
  <label for="hue"><span>Light colour</span><span>works when the light is on</span></label>
  <input id="hue" type="range" min="0" max="359" value="200">
</section>

<section class="box">
  <div class="lab"><span>Claw (hold to move)</span><span id="gripVal">0</span></div>
  <div class="three">
    <button id="gripClose" class="hold">Close</button>
    <button id="gripReset">Middle</button>
    <button id="gripOpen" class="hold">Open</button>
  </div>
</section>

<section class="box">
  <button id="snap" class="wide">Take a photo</button>
  <div id="photoMsg"></div>
  <div id="frame"><span>The photo shows here</span><img id="shot" alt="Photo from the car's camera"></div>
</section>

<details>
  <summary>Teacher set-up: wheel test, drive straight</summary>
  <p class="hint" style="margin-top:0">Wheel test: lift the car so the wheels are in the air (Brake at walls does not work here). Hold a button and only that one wheel should turn, the way the button says. It uses the Speed set above.</p>
  <div class="wheels">
    <div>Front left (M1)<button class="w hold" data-i="0" data-s="1">Forward</button><button class="w hold" data-i="0" data-s="-1">Back</button></div>
    <div>Front right (M3)<button class="w hold" data-i="2" data-s="1">Forward</button><button class="w hold" data-i="2" data-s="-1">Back</button></div>
    <div>Back left (M2)<button class="w hold" data-i="1" data-s="1">Forward</button><button class="w hold" data-i="1" data-s="-1">Back</button></div>
    <div>Back right (M4)<button class="w hold" data-i="3" data-s="1">Forward</button><button class="w hold" data-i="3" data-s="-1">Back</button></div>
  </div>
  <div class="box step" style="margin-top:0">
    <button id="trimL" aria-label="Trim left" disabled>−</button>
    <div><label for="trim"><span>Drive straight</span><span id="trimVal">–</span></label>
    <input id="trim" type="range" min="-30" max="30" step="1" value="0" disabled></div>
    <button id="trimR" aria-label="Trim right" disabled>+</button>
  </div>
  <p class="hint">Curves left when driving forward? Press + (or slide right). Curves right? Press −. The car remembers it.</p>
</details>

<p class="hint">Hold an arrow to drive. Let go and the car stops. Self-driving beeps three times before it moves; started here, it stops if this page is closed, the phone locks or goes away.</p>
<!-- LINE-FOLLOW -->
<p class="hint">Follow line: put the car on a black line, then tap. It beeps three times, standing still, then follows the line slowly. It stops when the line ends or is lost, when something is in front of it, when you tap again or press STOP, or if this page is closed.</p>
</main>
<div id="bar"><button id="stop2" class="stop" aria-label="Stop">STOP</button></div>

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
  var conn = { t: 'Looking for the car…', c: '' }, msg = null, auto = -1, mode = '–', brake = false;  // what the strip at the top shows
  // LINE-FOLLOW: lineWant = what the last tap asked for ('on' / 'off') until the car's answer shows it; lineNow = the car's last word
  var lineWant = null, lineWantAt = 0, lineNow = 0, lineQuiet = 0;   // (review 2 fix R14: the unused "previous code" variable is gone)
  // Review fixes (6 Dec 2026): lineRun0 = the car's run count when Start was tapped (C10), lineSawRun = a run began since,
  // lineEndUntil = a run just ended: look for its reason until then, lineOk = this module knows Follow line (has "line"),
  // lastLink = the module's last "link", busy = the request in flight (a STOP cuts it short, C1), drv = another phone drives (C6)
  var lineRun = -1, lineRun0 = null, lineSawRun = false, lineEndUntil = 0, lineOk = null, lastLink = 1, busy = null, drv = 0, painted = '';
  // Review 2 fixes: boot = the module's "boot" number (R11), stopSeq = STOP presses so far (R3)
  var boot = null, stopSeq = 0;
  var GIVE_UP = 'Could not reach the car: use its switch.';   // review fix C14: was 'Could not reach the car. Use the switch on the car.' (three lines at 568x320)
  var NOT_SURE = "STOP not confirmed: use the car's switch.";
  var WHY = [null, 'End of the line.', 'Something is in the way.', 'Battery is low.', 'Line sensor not found.',
    'Line lost. Put the car on the line.', 'The distance sensor sees nothing.', 'Three minutes are up.', 'The car lost the Wi-Fi link.'];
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

  function buzz(p) { if (navigator.vibrate) navigator.vibrate(p); }   // Android only; an iPhone ignores it
  // The strip at the top. First what the car just said to this phone, then the link, then what the car is doing.
  function paint() {
    var big, sub = conn.t, cls;
    if (msg && (msg.c === 'bad' || conn.c !== 'bad')) { big = msg.t; cls = msg.c; }   // a lost car outranks a mere hint
    else if (conn.c !== 'ok') { big = conn.c ? 'No car' : 'Looking for the car…'; sub = conn.c ? conn.t + '. Is it switched on?' : conn.t; cls = conn.c || 'wait'; }
    else if (held) { big = 'You are driving'; sub = 'Let go to stop.'; cls = 'drive'; }
    else if (drv) { big = 'Another phone is driving'; sub = 'STOP still works.'; cls = 'warn'; }   // review fix C6
    else if (lineNow === 1) { big = 'Following the line'; sub = 'Press STOP to end it.'; cls = 'line'; }   // LINE-FOLLOW
    else if (auto >= 2) { big = 'Self-driving'; sub = mode + '. Press STOP to end it.'; cls = 'auto'; }
    else if (brake) { big = 'Braking'; sub = 'Something is in the way.'; cls = 'warn'; }
    else { big = mode === '–' ? 'Car connected' : mode; sub = 'Car connected. Hold an arrow to drive. Let go to stop.'; cls = 'ok'; }   // review fix C15: "Car connected" kept in view
    if (painted !== big + '|' + sub + '|' + cls) {   // review fix C16: the strip is a live region: only write it when it changes
      painted = big + '|' + sub + '|' + cls;
      $('big').textContent = big; $('statusText').textContent = sub; $('ban').className = cls;
    }
    document.body.classList.toggle('off', conn.c === 'bad');
  }
  function setStatus(text, cls) { conn = { t: text, c: cls }; paint(); }
  function note(text, ms, cls) {
    msg = text ? { t: text, c: cls || 'warn' } : null;
    clearTimeout(noteTimer);
    if (ms) noteTimer = setTimeout(function () { msg = null; paint(); }, ms);
    paint();
  }
  function sw(id, on, text) {
    var el = $(id);
    el.classList.toggle('is', on); el.setAttribute('aria-pressed', on ? 'true' : 'false');
    el.querySelector('b').textContent = text;
  }
  function blank() {              // no readings: never leave old numbers on the screen
    $('dist').textContent = '–'; $('mode').textContent = '–';
    $('batt').textContent = '–'; $('batt').className = '';
    auto = -1; mode = '–'; brake = false;
  }
  function letGoLocally() {       // the car will not obey this press any more: drop it without sending anything
    held = null;
    if (active) { active.classList.remove('on'); active = null; }
    paint();
  }

  // ---- LINE-FOLLOW: the button's face. Only ever these four texts, all on the button's second line. ----
  function lineFace() {
    if (lineWant && Date.now() - lineWantAt > 3000) {   // no answer in 3 s: show what the car says
      if (lineWant === 'on' && !lineSawRun) note('Follow line did not start. Tap again.', 4000);   // review fix C9: say so
      lineWant = null;
    }
    if (lineWant === 'on') sw('line', true, 'Starting…');
    else if (lineWant === 'off') sw('line', true, 'Stopping…');
    else if (lineNow === 1) sw('line', true, 'Following – tap to stop');
    else sw('line', false, 'Tap to start');
  }
  function lineStatus(j, fresh, kind) {
    if (kind === 'line' && j.deny) {                 // the start was refused (the reason is shown by the notes above)
      lineWant = null;
      if (j.deny > 3) note('Tap Follow line again.', 3000);
    }
    lineOk = j.line !== undefined;   // review fix C1/C22 (review 2 fix R7: from every answer, fresh or not): the module always sends "line" if it knows Follow line
    if (j.lrun !== undefined) lineRun = j.lrun;
    if (!fresh || j.line === undefined) { lineNow = 0; lineFace(); return; }   // no readings: never show "Following" from memory
    var quiet = Date.now() < lineQuiet;              // just tapped start: the reading may still be from before the tap
    if (!(quiet && j.line !== 1)) {
      lineNow = j.line;
      // review fix C10: a code 2/3 counts only for a run this page has seen begin (a 1, or the car's run count moved on
      // since the tap), never one kept from an earlier run, after a refused start, or at page load
      // (review 2 fix R8: only a count that went UP; a module restart sets it back to 0 and clears lineRun0 in show())
      if (lineNow === 1 || (lineRun0 !== null && j.lrun !== undefined && j.lrun > lineRun0)) lineSawRun = true;
      if (lineNow === 1 && lineWant === 'on') lineWant = null;
      if (lineNow !== 1 && lineWant === 'off') lineWant = null;
      if (lineNow !== 1 && lineSawRun) {             // the run is over: look for why for 1.5 s (the reason may come one status later)
        lineSawRun = false; lineRun0 = null; lineEndUntil = Date.now() + 1500;
        if (lineWant === 'on') lineWant = null;
      }
      if (lineEndUntil && lineNow !== 1) {           // it stopped by itself: say why, once
        var why = (j.why && WHY[j.why]) || (lineNow === 2 ? WHY[4] : lineNow === 3 ? WHY[5] : null);
        if (why) { note(why, 5000); lineEndUntil = 0; }
        else if (Date.now() > lineEndUntil) lineEndUntil = 0;
      }
    }
    lineFace();
    if (lineNow === 1 && !j.brake) { mode = 'Line'; $('mode').textContent = mode; }   // short: the tile is narrow on a small phone
  }

  function show(j, kind) {
    fails = 0;
    lastLink = j.link; drv = j.drv ? 1 : 0;   // review fixes C3, C6
    if (j.link && msg && (msg.t === GIVE_UP || msg.t === NOT_SURE)) note('');   // review fix C4: the car answers again: back to the live state
    var fresh = j.age >= 0 && j.age < 1500;
    if (fresh) { auto = j.auto; brake = !!j.brake; mode = j.brake ? 'Braking' : (j.auto >= 0 && j.auto < MODES.length ? MODES[j.auto] : '–'); }
    if (!j.link) setStatus('The car is not answering', 'bad');
    else if (j.age < 0) setStatus('Connected, waiting for readings', '');
    else if (!fresh) setStatus('No readings from the car', 'bad');
    else setStatus('Car connected', 'ok');
    if (!fresh) blank();
    else {
      $('dist').textContent = j.mm > 0 && j.mm < 4000 ? Math.round(j.mm / 10) + ' cm' : '–';
      var b = $('batt');
      if (j.mv < 3000) { b.textContent = 'Off'; b.className = 'low'; }
      else { b.textContent = (j.mv / 1000).toFixed(1) + ' V' + (j.mv < 6800 ? ' low' : ''); b.className = j.mv < 6800 ? 'low' : ''; }
      $('mode').textContent = mode;
    }
    if (j.max && +$('speed').max !== j.max) { $('speed').max = j.max; speedText(); }
    if (j.maxturn) maxTurn = j.maxturn;
    if (j.halt) {
      // review 2 fix R11: a restart is told by the module's "boot" number; the jump rule is only for a module without it
      var moved = halt && j.halt !== halt;
      var restart = j.boot !== undefined ? boot !== null && j.boot !== boot : moved && !(j.halt > halt && j.halt - halt <= 20);
      if (restart) lineRun0 = null;   // review 2 fix R8: the module's run count starts again at 0: that is not a run
      if ((moved || restart) && !urgent.length) {
        if (!restart) note('STOP was pressed.', 2500, 'bad');   // by another phone
        else note("The car's Wi-Fi restarted. Press again.", 4000);   // review fix C11: the module restarted
      }
      halt = j.halt;
    }
    if (j.boot !== undefined) boot = j.boot;
    lastMv = fresh ? j.mv : -1;

    // The car refused this phone's last command: say why. A refused press is dropped, so
    // nothing starts later by itself; the button has to be pressed again.
    if (j.deny) {
      if (kind === 'go') letGoLocally();
      buzz([40, 60, 40]);
      if (j.deny === 2) note('STOP was pressed. Let go, then press again.', 4000, 'bad');
      else if (j.deny === 1) note('Another phone is driving.', 3000);
      else if (j.deny === 3) note('The car is not answering.', 3000, 'bad');
      else if (kind === 'go') note('Let go, then press again.', 3000);
    }

    if (fresh && j.avoid >= 0 && Date.now() > avoidHold) {
      avoid = j.avoid; $('avoid').disabled = false;
      sw('avoid', avoid === 1, avoid === 1 ? 'On' : 'Off');
    }
    if (fresh && j.trim !== undefined && j.trim !== 99) {
      $('trim').disabled = $('trimL').disabled = $('trimR').disabled = false;
      if (!trimTouched) { $('trim').value = j.trim; $('trimVal').textContent = j.trim; }
    }
    lineStatus(j, fresh, kind);   // LINE-FOLLOW
    var run = fresh && j.auto >= 2 && lineNow !== 1;   // self-driving is on: say so on its own buttons too (same size, nothing moves). MERGE: never both modes shown on
    $('autoOn').classList.toggle('run', run); $('autoOn').textContent = run ? 'Self-driving is on' : 'Start self-driving';
    $('autoOff').classList.toggle('hot', run);
    paint();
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
    var rec = { ctl: ctl, cut: false, path: path };
    var t = setTimeout(function () { ctl.abort(); }, 700);
    if (kind === 'idle') idle = rec;
    busy = rec;                     // review fix C1: a STOP pressed meanwhile cuts this short (unless it is the STOP)
    return fetch(API + path, { signal: ctl.signal, cache: 'no-store' })
      .then(function (r) { if (!r.ok) throw new Error('bad'); return r.json(); })
      .then(function (j) { show(j, kind); return true; })
      .catch(function () {
        if (!rec.cut && ++fails >= 2) { setStatus('No connection to the car', 'bad'); blank(); }  // cut short on purpose is not a failure
        return false;
      })
      .finally(function () { clearTimeout(t); if (idle === rec) idle = null; if (busy === rec) busy = null; });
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
    var s0 = stopSeq;               // review 2 fix R3: a gripper step cut short by a STOP is dropped, never sent after the STOP;
    // review 3 fix F3: a light or trim change is kept and goes out after the /stop (urgent requests always go first)
    return call(path).then(function (ok) { if (!ok && want[k] === null && (k !== 'g' || stopSeq === s0)) want[k] = v; return ok; });
  }
  function anySetting() { return want.c !== null || want.g !== null || want.b !== null; }

  // One request at a time, for ever: requests can never pile up behind each other.
  // Order: stops that must arrive, the held button, stops after a release, one-offs, settings, photo, status.
  async function pump() {
    for (;;) {
      var t0 = performance.now(), wait = 60, tried = false;
      try {
        if (urgent.length) {
          tried = true;             // review 2 fix R1: this pass sent an urgent request (its own retry pause stands)
          // review fix C1: the entry is remembered by name, because a STOP pressed during the request jumps to the front of the list
          var u = urgent[0];
          if (await call(num(u))) {
            if (urgent.indexOf(u) >= 0) urgent.splice(urgent.indexOf(u), 1);
            if (u === '/stop') urgent = urgent.filter(function (p) { return p !== '/x?on=0' && p !== '/l?on=0'; });   // the module's /stop ends both modes too
            urgentTries = 0; wait = 0;
            if (u === '/stop' && !lastLink) note(NOT_SURE, 0, 'bad');   // review fix C3: the module answered, but the car is not answering it
            else if (!msg || /^(Stopping|Trying)/.test(msg.t)) note(u === '/stop' ? 'Stopped.' : u === '/l?on=0' ? 'Line following stopped.' : 'Self-driving stopped.', 2500, u === '/stop' ? 'bad' : 'ok');
          }
          else if (urgent[0] !== u) { wait = 0; }   // review fix C1: a STOP came in meanwhile: send it now; this try does not count
          else if (++urgentTries >= 60) { urgent.shift(); urgentTries = 0; note(GIVE_UP, 0, 'bad'); }
          else { note('Trying to stop the car…', 2000, 'bad'); wait = 120; }
        } else if (held) {
          await call(num(held.go() + '&h=' + held.h), 'go');
          if (held && want.g !== null) await setting('g');   // the gripper may be worked while driving
          wait = held ? TICK - (performance.now() - t0) : 0;
        } else if (stops > 0) {
          stops--;
          await call(num(stopPath));
          wait = 40;
        } else if (todo.length) {
          var one = todo.shift();   // LINE-FOLLOW: the answer to a "start follow line" is marked, so a refusal reaches the button
          await call(num(one), one.indexOf('/l?on=1') === 0 ? 'line' : undefined); wait = 0;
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
      if (!tried && urgent.length) wait = 0;   // review 2 fix R1: a STOP pressed during this pass goes out now, with no pause
      if (wait > 0) await sleep(wait);
    }
  }

  // ---- hold-to-move buttons: driving, turning and the wheel test ----
  function noStart() { todo = todo.filter(function (p) { return p.indexOf('/x?on=1') !== 0; }); noLineStart(); }
  // LINE-FOLLOW: wherever a waiting "start self-driving" is dropped, a waiting "start follow line" is dropped too
  function noLineStart() {
    todo = todo.filter(function (p) { return p.indexOf('/l?on=1') !== 0; });
    if (lineWant === 'on') { lineWant = null; lineFace(); }
  }
  function start(el, cmd, h) {
    if (!h) { note('Connecting to the car…', 2000); return; }   // no answer from the car yet
    if (active) active.classList.remove('on');
    cmd.h = h;                    // the STOP count when the finger landed, not when the press began to count
    held = cmd; active = el; el.classList.add('on'); buzz(20);
    if (msg && msg.c !== 'bad') note('');   // an old hint must not hide "You are driving"
    // review fix C2: nor may a STOP confirmation (red "Stopped." while the car drives), unless that STOP is still on its way
    else if (msg && urgent.indexOf('/stop') < 0 && /^(Stopped\.|Stopping…|STOP was pressed)/.test(msg.t)) note('');
    paint();
    noStart();                    // driving by hand takes over: a "start self-driving" still waiting is dropped
    kick();
  }
  function cancelPresses() { cancels.forEach(function (f) { f(); }); }
  function release(el) {
    if (!held || (el && el !== active)) return;
    stopPath = held.stop; held = null; stops = 3;
    if (active) { active.classList.remove('on'); active = null; }
    paint();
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
      if (pend) note('Hold the button down to drive.', 2000);   // too short a tap to count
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
  function addUrgent(path) {
    if (path === '/stop') {         // review fix C1: the STOP always goes to the FRONT, with a fresh count of tries,
      urgent = urgent.filter(function (p) { return p !== '/stop'; }); urgent.unshift('/stop'); urgentTries = 0;
      if (busy && busy.path.indexOf('/stop') !== 0) { busy.cut = true; busy.ctl.abort(); }   // and cuts short whatever is in flight
    } else if (urgent.indexOf(path) < 0) urgent.push(path);
    kick();
  }
  function stopAll() {            // sent again and again until the module has answered it
    cancelPresses(); letGoLocally(); stops = 0;
    noStart();
    stopGrip(); want.g = null;
    note('Stopping…', 2000, 'bad'); buzz(60);
    stopSeq++;                      // review 2 fix R3: a setting cut short by this STOP is not tried again
    addUrgent('/stop');
    if (lineNow === 1) { lineWant = 'off'; lineWantAt = Date.now(); lineFace(); }   // LINE-FOLLOW
  }
  Array.prototype.forEach.call(document.querySelectorAll('.stop'), function (el) {   // the STOP in the pad and the STOP bar
    el.addEventListener('pointerdown', function (ev) { ev.preventDefault(); stopAll(); });
    el.addEventListener('click', stopAll);
    el.addEventListener('contextmenu', function (ev) { ev.preventDefault(); });
  });
  $('autoOn').addEventListener('click', function () {
    if (auto >= 2) { note('It is already self-driving.', 2500); return; }
    if (held) { note('Let go of the drive button first.', 3000); return; }
    if (lastMv >= 3000 && lastMv < 6800) { note('Battery too low for self-driving (needs 6.8 V).', 4000); return; }
    noStart();                    // never more than one start waiting
    todo.push('/x?on=1&h=' + halt);
    kick();
  });
  $('autoOff').addEventListener('click', function () {
    noStart();
    note('Stopping…', 2000, 'bad');
    addUrgent('/x?on=0');
  });

  // ---- LINE-FOLLOW: one button. Tap starts; tap again stops (sent again and again until the module has answered). ----
  // Tapped while self-driving it is sent all the same: the car ends self-driving first, then checks for the line.
  $('line').addEventListener('click', function () {
    if (lineNow === 1 || lineWant === 'on') {
      noStart();
      note('Stopping…', 2000, 'bad');
      addUrgent('/l?on=0');
      lineWant = 'off'; lineWantAt = Date.now(); lineFace();
      return;
    }
    if (lineWant === 'off') { addUrgent('/l?on=0'); return; }   // still stopping: a second tap never starts it again
    if (held) { note('Let go of the drive button first.', 3000); return; }
    if (!halt) { note('Connecting to the car…', 2000); return; }
    if (lineOk === false) { note('This car has no Follow line yet.', 4000); return; }   // review fix C1/C22: the module never reports "line": send nothing
    if (lastMv >= 3000 && lastMv < 6800) { note('Battery too low to follow a line (needs 6.8 V).', 4000); return; }
    noStart();                    // never more than one start waiting
    todo.push('/l?on=1&h=' + halt);
    lineWant = 'on'; lineWantAt = Date.now(); lineQuiet = lineWantAt + 700;
    lineRun0 = lineRun; lineSawRun = false; lineEndUntil = 0;   // review fix C10
    lineFace();
    kick();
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
    if (photoCount < 0) { note('Connecting to the car…', 2000); return; }
    if (photoWait) return;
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
  // − and + beside a slider move it one step, exactly as if it had been slid.
  function stepper(btn, id, d) {
    $(btn).addEventListener('click', function () {
      var el = $(id);
      if (el.disabled) return;
      el.value = +el.value + d * (+el.step || 1);
      el.dispatchEvent(new Event('input')); el.dispatchEvent(new Event('change'));
    });
  }
  stepper('slower', 'speed', -1); stepper('faster', 'speed', 1);
  stepper('trimL', 'trim', -1); stepper('trimR', 'trim', 1);
  paint();
  pump();
})();
</script>
</body>
</html>
)PAGE";
