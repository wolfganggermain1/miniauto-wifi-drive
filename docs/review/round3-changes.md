# Changes made after the round-2 referee's "NOT YET" verdict

The round-2 referee left 2 MEDIUM open (C1, R5) and 11 LOW (R7, R16, R18, R27, R28, R29, R31, R35, C2, C3, C4).
The files as that referee saw them are kept as *.bak-20261205-review3 next to the working files
(robot_wifi/robot_wifi.ino.bak-20261205-review3, robot_wifi/page.h.bak-20261205-review3, car_control/car_control.ino.bak-20261205-review3).

## Changed

- **C1 (MEDIUM, hand-gesture start cancelled by a stale `autoByLink`).** car: `autoByLink = false` in `autoStop()` (the run is over), `autoByLink = false` when the hand gesture arms (`autoSet(AUTO_ARMED)` path in autoUpdate), and report bit 5 is now `autoByLink && autoState >= AUTO_COUNTDOWN` (ARMED is never reported as phone-started).
- **R5 (MEDIUM, one web-server task: a slow page or photo download on one phone could delay another phone's STOP).** ino: two esp_http_server instances. Port 80 (`web`): only `/` (the page) and `/photo.jpg`. Port 81 (`control`, own task, priority +1, `ctrl_port` +1, `send_wait_timeout = 1`): `/s`, `/d`, `/w`, `/stop`, `/x`, `/a`, `/c`, `/g`, `/b`, `/snap`. Sockets: 3 + 7 open, plus 3 internal each = 16 (CONFIG_LWIP_MAX_SOCKETS is 16). Control answers carry `Access-Control-Allow-Origin: http://<AP address>` (`pageOrigin`). page: `var API = location.protocol + '//' + location.hostname + ':81'` is put in front of every command and status request (`fetch(API + path ...)`); the photo is still fetched from the page's own origin.
- **C2.** ino USB `CAR X|1`: calls `phoneHere()` first, so the bench start gets the normal 5 s; the reply says so.
- **C3.** ino onStop: every `/stop` raises `haltGen` again (the round-2 "late retry does not latch" change is reverted: when in doubt the car stays stopped).
- **C4.** ino: `phoneHere()` (stamps `phoneSeenMs`, `phoneEver`) is called on entry of onPage, onPhoto, onDrive, onWheel, onStop, onAuto, and still in sendStatus.
- **R7.** ino linkWatch reads `linkCallbackMs` before `millis()`.
- **R35.** car: an `X|1` that arrives through the Wi-Fi module in the first 2 s after the car is switched on is ignored (`if (fromLink && millis() < 2000) return;`).

## Not changed (LOW, accepted)
R16 (400 ms driver window on slow Wi-Fi), R18 (a press that cuts a photo download short loses that photo; the page says to take another), R27 (two tabs on one phone), R28 (USB DRIVE is a bench command and ignores the STOP latch), R29 (a slow swipe that starts on the drive pad), R31 (Hiwonder's averaging filter treats "nothing in range" as -1; pre-existing).
