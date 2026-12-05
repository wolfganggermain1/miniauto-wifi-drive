# Merged Finder report (4 finders, de-duplicated and renumbered)

Target: Hiwonder miniAuto robot car. Files under

- robot_wifi/robot_wifi.ino, robot_wifi/wifi_settings.h (ESP32-S3 firmware) ["ino" below]
- robot_wifi/page.h (phone page) ["page"]
- car_control/car_control.ino, car_control/Ultrasound.cpp, Ultrasound.h (Arduino Uno firmware) ["car"]

Each issue lists the finder tags it came from. The finders' full wording (with all line references) is in the same folder as this file:
finder_A_esp32.md, finder_B_page.md, finder_C_car.md, finder_D_cross.md. Read them for the complete argument.
Points: CRITICAL = 10, MEDIUM = 5, LOW = 1. Where finders disagreed with each other, both views are noted.

## Claimed CRITICAL

1. [A-C1, D-C2, A-M9] **One-shot commands and setting slots never expire.** ino 396-407 (queueOnce), 422-432 (drained in onCarAsks), 626-631 (onAuto). A queued `X|1` (start self-driving) is delivered whenever the car next polls, even minutes later (car was off / link down): the car starts self-driving with nobody touching anything. The queue holds 8; when full, `X|0` is dropped (return value ignored, page gets 200) while stale `X|1` entries stay. Light/gripper/trim slots also have no age: a stale gripper move happens when the link returns. The page lets Start be tapped while it says "The car is not answering" (page 285).

2. [A-C2, C-M11] **Stale answer after an aborted read.** ino 441 with core esp32-hal-i2c-slave.c 484-497, 928-932, 809. Claim: if the Uno gives up on a read (3 ms timeout) no STOP reaches the slave, so the TX FIFO reset never runs; the callback still loads 18 bytes; at the next poll the Uno reads the OLD 18 bytes (a stale drive command) and the new answer (possibly a stop) is lost. The Uno has no sequence or duplicate check (car 392-397). Counter-view from Finder D: on the ESP32-S3 the slave clears its send buffer after each read (on STOP), so an old answer is not resent.

3. [C-C1, A-M1, D-L2] **A command is lost for good when one poll fails.** ino 418-432 removes the command when the car asks, not when delivery is confirmed; car 392-401 drops a short/timed-out read. Causes of a failed read: SoftwareSerial radio bytes block interrupts ~1 ms each during the 1.8 ms read (limit 3 ms); the ESP32 stretching the clock > ~1.2 ms. If the lost command is `X|0`, self-driving carries on for up to 3 minutes (it feeds its own watchdog, car 276). `cmdsSent` over-counts.

4. [D-C1, A-M7, D-M3] **Two phones: STOP is not latched and "who is in charge" depends on phone clocks.** page 158 (`seq = Date.now()`), 227-230, 279-284; ino 513-525, 565-566. A stop from phone B is overwritten by phone A's next "go" within 150 ms if A's numbers are higher; if B's are higher, A's presses are silently refused for 3 s and then a still-held button moves the car again. A second phone can never keep the car stopped.

5. [B-C1, D-M2] **The self-driving stop from the page is one HTTP request, never retried.** page 225-226 (`todo.shift()` before the request finishes), 205 (700 ms timeout), 280, 286. If that single `/x?on=0` is lost, self-driving continues (up to 3 min). Finder B adds that the STOP button's three drive stops "probably do not end self-driving"; Finder D says they do (car 298: any M command calls autoStop), so only the "Stop self-driving" button is exposed.

## Claimed MEDIUM

6. [A-M6, B-M2] **The photo download can block the single-worker web server.** ino 612-624 (onPhoto sends while holding jpgLock), 544 (page send); page 196 (`img.src` fetch runs outside the pump, a second request in flight). A phone on weak Wi-Fi during `/photo.jpg` can stall every other request, including `/x?on=0` and drive stops, for the send timeout (seconds).

7. [D-M1, A-M8, B-L21] **A late "go" can be accepted after the stops.** ino 521 (after 3 quiet seconds any number passes), 354/419 (freshness measured from arrival at the module); page 205, 231-234. A request delayed by TCP retransmission, or a restored/reloaded tab re-sending a state-changing GET (`/d` go, `/x?on=1`), moves the car ~500-800 ms or starts self-driving with no button held.

8. [A-M5, C-M2, D-M5] **I2C timing margin and bus hang.** car 392, 346; ino 412-444, 482-492. 18 bytes take ~1.75 ms of the 3 ms limit; the ESP32 answers from a task while stretching the clock with no limit. If the Uno aborts mid-byte the ESP32 may hold SDA low on a 0 bit ('$' = 0x24; the "starts with 0xFF" protection covers the first byte only); the Uno's timeout handler does not clock the bus free. Then the ultrasonic sensor (0x77) and the link are both dead; `linkWatch` recovers only after 2 s, max 3 tries, and never if `carAsked == 0`. An unpowered ESP32 may clamp the lines. (Adjacent to the frozen setWireTimeout call.)

9. [A-M3] **Race in linkWatch.** ino 483-485: `now` is read, then the slave task stores a newer `carAskedMs`; `now - carAskedMs` wraps to ~4e9 >= 2000, so `Wire1.end()/begin()` runs during normal traffic. Same pattern in sendStatus (533, negative age) and linkAlive (475, brief false "link lost").

10. [A-M4, D-L12] **Wire1.end() while a slave callback runs on the other core.** ino 489: i2cSlaveDeinit deletes the task and frees the Wire buffers without waiting; a callback still writing txBuffer touches freed memory. Re-attaching the pins may glitch the shared bus.

11. [A-M2, D-M6] **USB `CAR` command injection.** ino 720-723 checks only the first character: `CAR A|1$M|90|100|0` is handed to the car as two commands, the second a full-speed drive that bypasses MAX_SPEED and the "not M or W" rule. Needs the USB cable.

12. [A-M10, D-L15] **Denial of the stop by another client.** ino 579-582, 628, 648: repeated `/a` requests fill the once-queue so `X|0` cannot be queued; only 2 stations may join, so a teacher's phone may be locked out.

13. [A-M11] **Photo privacy.** ino 607-624, 247: any client can trigger photos repeatedly and any later client can fetch the last one, kept in RAM indefinitely.

14. [A-M12] **Wi-Fi password shown on screen tap.** ino 689, 785-789 (requested by the owner): anyone near the car can read it, join and drive.

15. [B-M1, B-M14, D-L4] **Ordering inside the page's pump.** page 225 vs 231, 286, 292, 329: "Stop self-driving" joins the BACK of an unbounded one-off queue (each item up to 700 ms); after a release, queued one-offs are sent BEFORE the drive stops; tapping Start right after a release races with the trailing stops (which cancel the countdown).

16. [B-M3] **STOP and hold buttons listen only for pointerdown.** page 284: no click fallback (iOS < 13, some assistive tech), while Start self-driving uses click: it could be started but not stopped with the red button.

17. [B-M4] **A scroll swipe on the pad drives the car.** page 28-29, 41: `touch-action:none` on every button blocks scrolling; the page is taller than the screen; swiping on an arrow fires pointerdown.

18. [B-M5] **Sliders react to accidental touches.** page 41, 334-335: a stray touch on the trim slider sends `/b` (EEPROM) with a value nobody chose; same for speed and colour.

19. [B-M6] **Unknown trim is shown as 0.** page 139, 192, 335: before the car reports its trim the slider sits at 0; nudging it overwrites the stored calibration (currently 8).

20. [B-M7] **Layout shift above the pad.** page 18-26, 67, 73, 187: status/mode text wrapping moves the pad by ~20 px under a descending finger.

21. [B-M8, D-L13] **Gripper hold timer.** page 308-319, 340-342, 279-283: not cleared on blur / hidden / STOP; one timer variable shared by Close and Open.

22. [B-M9, D-L7, D-L6, A-L3] **Photo flow races.** page 193-199, 327; ino 779: the "before" count is taken from the first answer after the tap and may already include the new photo -> false "No photo came back"; `photoWanted = false` after takePhoto swallows a request made during a photo; `snap` field unused.

23. [B-M10, D-L14] **Stale readouts when the connection drops.** page 209, 187: distance, battery, Mode ("Ready" while self-driving) and "Braking" keep old values.

24. [B-M11] **Sequence number above 32 bits.** page 158: `n` ~1.76e12; if the firmware parsed it as 32-bit every later "go" would be ignored.

25. [B-M12] **Wrong stop for a wheel test.** page 250, 255, 280: STOP always sends the drive stop; pressing a drive arrow while a wheel button is held replaces `held`, so `/w?...&s=0` is never sent.

26. [B-M13] **A synchronous throw kills the pump for ever.** page 204, 222, 347: no try/catch around the loop body; e.g. `new AbortController()` missing on an old browser.

27. [C-M1] **No integrity check on I2C commands.** car 392-397, 367-380: one flipped bit turns speed 10 into 90 or `X|0` into `X|1`.

28. [C-M3, D-L3] **Avoid brake fails open and reacts late.** car 454, 414; Ultrasound.cpp 98, 103-112: a failed read gives 0 -> brake never acts while the page still shows "On"; the 3-sample average at 250 ms delays braking up to ~750 ms; 0 / 0xFFFF samples distort the average.

29. [C-M4] **One command per poll.** car 390: if the module queued commands faster than 20/s the car would work through a backlog of old M commands and stops would wait behind it (depends on the module's queue policy).

30. [C-M5] **No priority between USB, radio and Wi-Fi.** car 383-397, 303: a script or the radio repeating M commands overrides the phone's stop.

31. [C-M6] **Software PWM freezes while loop() is blocked.** car 106-112, 417-422, 436-450, 368: each T line costs ~22 ms via SoftwareSerial; the R diagnostic now also fires every second during Wi-Fi driving (+~35 ms) because link bytes count toward rxCount; plus I2C waits.

32. [C-M7, D-L1] **A cut-off frame leaves a partial command that the next frame's leading '$' executes.** car 374-376, 394-397; ino 436 (comment says the leading '$' "clears" it): e.g. `B|-30` -> `B|-3` (EEPROM), `M|90|30|-10` -> `M|90|30|-1`.

33. [C-M8] **A stray byte before a USB/radio command drops it.** car 295, 377: frames from USB/radio do not start with '$'; a newline or noise byte makes `X|0$` unparseable.

34. [C-M9] **The hand gesture can start self-driving unintentionally.** car 198-216.

35. [C-M10, D-M4] **Self-driving does not notice a dead link and has no stop on the car.** car 276, 235: if the phone leaves range or the ESP32 resets, it continues for up to 3 minutes.

## Claimed LOW

36. [A-L1] Telemetry fields read half-updated across tasks; age slightly negative (ino 450, 452, 533, 475).
37. [A-L2] onCarAsks takes `now` before the critical section; a `setMotion` stamped later makes `now - driveAt` wrap and discards a fresh command, possibly a stop (ino 416-419).
38. [A-L4] The loop task can block on jpgLock (portMAX_DELAY) while onPhoto sends; `delay(2500)` (ino 292, 304).
39. [A-L5] Absolute-time comparisons break at the 49.7-day millis() wrap (ino 332, 338, 789, 793).
40. [A-L6] `atoi` on out-of-range input; a value longer than 11 chars falls back to the default (angle 90 = forward) (ino 508, 561).
41. [A-L7] Return values ignored (queueOnce, httpd_register_uri_handler); a refused "go" still returns 200 (ino 580, 628-629, 638, 569).
42. [A-L8] Repeated Start taps queue duplicate `X|1`; `queueOnce(times=3)` can queue partially.
43. [A-L9] Unchecked heap_caps_malloc for fb/bounce; pushFrame waits for ever (ino 119-120, 84).
44. [A-L10] USB JPEG write can stall the loop with no host attached (ino 281-282).
45. [A-L11] Very long passwords are clipped on the card; the card is redrawn and the station count polled every loop (ino 689, 685, 794).
46. [A-L12, D-L5] Worst-case run-on after the phone is lost is ~800-850 ms (300 ms freshness + poll + 500 ms watchdog).
47. [A-L13] snprintf result used as send length without clamping in sendStatus (ino 530-538).
48. [B-L1] A press during a `/s` call waits for it, then up to 60 ms more (page 171, 237-241).
49. [B-L2, D-L11] STOP replaces the one-off queue, dropping a pending avoid toggle or `/snap`; the UI then disagrees (page 280).
50. [B-L3] Light, gripper and trim are sent once and lost silently on failure (page 213-216, 336).
51. [B-L4] Avoid state can stay wrong while status is not fresh; first tap from unknown always sends "on" (page 191, 290).
52. [B-L5, B-L6, D-L8, D-L9] Light and gripper state are never read back: wrong after page load, after a Uno reset, and after self-driving took over the light.
53. [B-L7] Trim slider can jump under the finger (1.5 s timer) (page 333-336).
54. [B-L8, B-L9] Photo display gaps: no onerror; count resets on module reboot so a cached `?c=1` may show an old photo; timeout only evaluated inside show(); no disabled look.
55. [B-L10] Speed is fixed at press time (page 268).
56. [B-L11] If `max` < slider minimum (15) the slider clamps above the cap; `maxturn` 0 ignored (page 189-190).
57. [B-L12] "Connected, no readings yet" also shows when readings have stopped (page 180).
58. [B-L13] Sliding off a held button does not stop the car (pointer capture) (page 248, 261).
59. [B-L14] "Start self-driving" is silently ignored while a button is held (page 285).
60. [B-L15] `aspect-ratio` needs iOS 15 (page 30).
61. [B-L16] Zoom disabled (page 11).
62. [B-L17] Accessibility: labels read "Avoid brakeOn", no aria-pressed, hold buttons not keyboard-usable.
63. [B-L18] Wording/styling: "Stop self-driving" is grey beside a green Start; "Avoid brake" and gripper "Reset" unclear; raw gripper number; colour slider inert while the light is off.
64. [B-L19] Reload while holding: the stops are not sent, only the watchdog stops the car (page 341).
65. [B-L20] Several tabs/phones each run their own polling.
66. [B-L22] Holding a gripper button drives the servo into its end stop.
67. [B-L23] Mode text may overflow at 375 px.
68. [B-L24] Wheel-test "Forward" for the right-hand motors and the trim hint direction are unverified against the car.
69. [B-L25] `/s` keeps polling in a background tab.
70. [C-L1] autoSet stamps millis() instead of the caller's `now` (car 166): safe today, fragile.
71. [C-L2] `X|1` during manual driving or a wheel test does not clear carSpeed/testMotor: up to 500 ms of movement inside the "stand still" countdown (car 184-187).
72. [C-L3] 0xFFFF ("nothing in range") counts as an invalid reading: self-driving in open space stops itself after 600 ms; -1 in the filter (car 196).
73. [C-L4] Ultrasound partial read fills only the low byte (Ultrasound.cpp 53-64).
74. [C-L5] A module answering 0x00 bytes resets linkMiss so back-off never starts (car 393).
75. [C-L6] endTransmission() result of the 7-byte write is ignored (car 432).
76. [C-L7] Wi-Fi bytes are mixed into the radio's R diagnostic (car 368-373).
77. [C-L8] car_control/build/*.hex is older than the source (lacks `testMotor = -1` and the 7-byte report).
78. [C-L9] 7-byte report vs an ESP32 expecting exactly 6 (Finder D: the ESP32 accepts 6 and 7).
79. [C-L10] Wire.begin() in a global constructor; internal 5 V pull-ups on a bus shared with a 3.3 V part (Ultrasound.cpp 7-10).
80. [C-L11] PWM period is 50 Hz, not the 500 Hz the name says; one shared previousTime_us (car 81, 111) (frozen area).
81. [C-L12] Each `B` blocks ~3.3 ms per EEPROM byte and wears the cell if a slider streams values (car 320-321).
82. [C-L13] `C` values cut to 8 bits; toInt() overflow (car 307, 286).
83. [C-L14] The self-driving back-up step drives backwards blind for 600 ms (car 253-258).
84. [C-L15] Battery is checked only at the end of the countdown, never while driving (car 225).
85. [C-L16] handSince/badSince use 0 as "not set" (car 201, 237).
86. [C-L17] handle() runs while the Wire receive buffer is still being read (car 394-396): fragile.
87. [C-L18] The wheel test bypasses the avoid brake (car 459-464).
88. [C-L19] tone() (Timer2) disturbs SoftwareSerial timing during beeps.
89. [D-L10] A gripper/trim request after each "go" can stretch the gap past 500 ms; trim's EEPROM write pauses the PWM ~7 ms (page 229; car 320-321).
90. [D-L16] `lru_purge_enable` can close a socket that still holds a stop request (ino 653).

Totals claimed: 5 critical, 30 medium, 55 low.
