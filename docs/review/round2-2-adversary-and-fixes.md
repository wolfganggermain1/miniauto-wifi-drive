# Round 2: Adversary verdicts, and what the author changed afterwards

## Adversary: 4 disproved (all LOW), 31 confirmed

Disproved:
- R23: the local `char phones[28]` lives only inside drawWifiCard and nothing there uses the global table; shadowing changes no behaviour.
- R25: a short tap doing nothing is deliberate (the 90 ms swipe guard from round 1), and safe.
- R32: no audible "go" beep then stop beep: the 2000 Hz tone is replaced within 1-2 ms by the 700 Hz stop tone; wheels never turn.
- R33: dropping a setting after 1.5 s is the stated design; the slider re-syncs from the next reading; the status line already says the car is not answering.

Confirmed (with notes): R1, R2, R3, R4 (real but overstated: a phone can stop it once it rejoins; hand-started runs the same way), R5 (design from before; per-send timeout), R6 (overstated as MEDIUM: I2C answers still work in their own task), R7 (narrow window; "never restarts" only when the bus stays stuck), R8 (deliberate limit; overstated), R9 (overstated), R10 (LOW-sized), R11 (stutter only; overstated), R12, R13, R14, R15, R16, R17, R18, R19, R20, R21, R22, R24, R26, R27, R28, R29, R30, R31 (the [-1,-1,500] case existed before today), R34, R35.

## What the author changed after round 2 (in the WORKING files, not in the frozen copy)

Working files: robot_wifi/robot_wifi.ino, robot_wifi/page.h, robot_wifi/wifi_settings.h, car_control/car_control.ino, car_control/Ultrasound.cpp

- R1, R19: page: the STOP count is remembered when the finger lands (`var h = halt` in the pointerdown handler, passed to `start(el, cmd, h)`); every hold button registers its "forget the waiting press" function in `cancels[]`; `stopAll()` and `letGoAll()` call `cancelPresses()`.
- R2: ino mayGo: `if (!ip) return GO_BAD;`; mayStop: `if (!ip) return true;` (a stop is obeyed, no driver bookkeeping); onAuto refuses a start with ip 0.
- R3: page: `noStart()` removes any waiting `/x?on=1`; called when a hold begins (start()), in stopAll, in the Stop self-driving handler, and before queuing a new start (never more than one waiting).
- R4: phone-started self-driving is now tied to a phone. car: report flags bit 5 = `autoByLink && autoState != AUTO_OFF`. ino: `phoneSeenMs` / `phoneEver` are set on every HTTP answer (sendStatus); `phonePresent()` = a request within the last 5 s; in onCarTells: `if (bit5 && !phonePresent()) autoOff();` (this also covers a module restart: after a restart no phone has been seen). The Uno's own `autoByLink && linkMiss >= 20` stop stays. Hand-started self-driving is unaffected (bit 5 clear).
- R5: not changed (single server task; send timeout 2 s per send). Known limit: with two phones, one on very weak Wi-Fi can delay the other's STOP by a few seconds; the wheels stop by the car's watchdog, phone-started self-driving is additionally covered by R4 only if no phone is in touch at all.
- R6: ino: linkWatch now runs in its own task (linkTask, every 50 ms), no longer from loop().
- R7: ino: `linkCallbackMs` is stamped when a callback starts; linkWatch ignores an `inLinkCallback` flag older than 100 ms (a dead task cannot block restarts). The small check-then-end window remains.
- R8: wifi_settings.h `MAX_PHONES 4`, used in softAP.
- R9, R15: page show(j, kind): any non-zero deny on a reply to a "go" drops the press (codes 4 and 5 show "Let go, then press again."); a deny on another kind of request no longer drops a held press.
- R10: page pump: after the status fetch, `if (held || urgent.length || stops) wait = 0;`.
- R11: ino onAuto: refuses a start with GO_OTHER_PHONE while another phone is driving.
- R12: page: first status fetch is immediate (`lastStatus = -1000`); a press before any answer does not start (`if (!h)` in start(), note "Connecting to the car…").
- R13: ino onStop: `if (inOrder(...)) haltGen++;` (a late, abandoned retry still stops but does not latch again).
- R14: page: after 60 failed tries a lasting note "Could not reach the car. Use the switch on the car."; comments corrected ("until the module has answered").
- R17: ino: `photoIp` remembers who asked; onPhoto gives the photo only to that phone.
- R20: ino USB CAR: only exactly `X|1` and `X|0` are accepted for X.
- R21: ino setup: `haltGen = (esp_random() % 30000) + 1;`.
- R22: STATUS label is now `stop_count=` (plus `phone_watching=`).
- R23: local renamed to `line` (cosmetic).
- R24: page stopAll: `want.g = null`.
- R25: page: a too-short tap shows "Hold the button to drive."
- R26: page: the repeating battery note is gone; tapping Start with a low battery shows the note and sends nothing.
- R30: ino updateEyes reads `lastCommand` before `millis()`.
- R31: car: `close` is back to `distanceMm > 0 && distanceMm < BRAKE_MM`; a separate counter `zeroReads` counts sensor reads that returned 0 in a row (autoUpdate, every 60 ms); `noSensor = zeroReads >= 5`; `brakeNow = avoidOn && forward && (close || noSensor)`. The filter itself (Hiwonder's) is unchanged.
- R33: ino: settings (`/a`, `/c`, `/g`, `/b`) are refused with GO_NO_CAR when the car is not polling; the page shows "The car is not answering."
- R34: ino: the red STOP's wheel stop is handed to the car three times (`setMotion("M|90|0|0", true, 2)`, `stopRepeats`).
- R35: ino: a start is accepted only if the car polled within the last 250 ms (`carJustAsked()`), and a waiting start lives 600 ms (`START_FRESH_MS`), less than the car needs to boot.
- Not changed: R16 (400 ms window), R18 (photo lost if a press cuts the download: the page says to take another), R27 (two tabs on one phone), R28 (USB DRIVE is a bench-test command), R29 (a slow swipe on the pad).

Mock tests run by the author on the page after these changes (headless browser, fake car): finger lands on an arrow and STOP is pressed 30 ms later -> only /stop is sent, no "go"; another phone's STOP during the 90 ms wait -> one "go" with the old count, refused, press dropped; Start tapped three times on slow Wi-Fi then an arrow held and released -> no start is sent after the release; refusal code 5 -> press dropped with a note; press before the first answer -> nothing sent; STOP with failing network -> retried until answered; never more than one request in flight.
