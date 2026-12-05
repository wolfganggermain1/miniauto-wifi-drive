# Adversary report on the 90 merged Finder issues: 14 disproved, 76 confirmed

## The four library-dependent issues (2, 8, 9, 10)

- **Issue 2: confirmed, but rated too high.** When the Uno's I2C read times out, `twi_handleTimeout` (twi.c) only runs `twi_disable(); twi_init();`. It never sends a STOP. On the S3 the slave clears its send buffer only on STOP, in the "transfer complete" branch of the slave interrupt handler (`//reset TX data  i2c_ll_txfifo_rst(i2c->dev);`). The reset inside `i2cSlaveWrite` sits under `#if CONFIG_IDF_TARGET_ESP32`, so it does not run on the S3. So an answer that has started loading can stay in the 32-byte buffer; the next `i2cSlaveWrite` then only gets the free space, and the Uno reads the old 18 bytes. Finder D's counter-view holds only when a STOP arrives. Why the rating is too high: the stale answer is only about 50 ms old; a lost drive stop is covered by the 500 ms watchdog, and `X|0` is queued three times, so one bad poll cannot lose all three copies.
- **Issue 8: confirmed.** The timeout handler does no clocking to free the bus, so a mid-byte abort can hold the data line low until `linkWatch` restarts the ESP32 side about 2 s later. One sub-claim is wrong: "never recovered if `carAsked == 0`": `carAsked` goes up inside the callback, which runs before any data bit is sent.
- **Issue 9: confirmed, but very rare.** The slave task is created with `xTaskCreate(i2c_slave_task, "i2c_slave_task", 4096, i2c, 20, ...)`: priority 20, not pinned. It can preempt `loop()` between ino lines 483 and 485, so the wrap-around can happen. The window is under a microsecond, and the cost is one link restart.
- **Issue 10: confirmed, but rare.** `TwoWire::end()` takes the Wire lock, then runs `i2cSlaveDeinit` -> `vTaskDelete` -> `freeWireBuffer()`. `onRequestService` and `TwoWire::write` take no lock and write straight into `txBuffer`. The clash can only happen when a poll lands exactly on a restart, and restarts only happen after 2 s with no polls.

## The 14 disprovals

| # | Why it is not an issue |
|---|---|
| 14 | The owner asked for this explicitly. Anyone close enough to tap the screen can also pick the car up or switch it off. |
| 24 | The firmware reads `n` as 64-bit: `uint64_t n = strtoull(v,...)` with `v[24]` (ino 516-519). JavaScript numbers are exact at about 1.76e12. |
| 25 | The drive stop sends `M|90|0|0`, and the car's M handler sets `testMotor = -1` (car 299). The watchdog does the same (car 409). The wheel test is always stopped. |
| 26 | Nothing in `call()` can throw straight away on current iOS or Android: `AbortController` exists, and errors in `show()` are caught by the `.catch` (page 208-209). |
| 29 | The module cannot build a backlog. It keeps one drive slot (newest wins) with a 300 ms age limit (ino 357-359, 369-374, 418-421). M commands never enter the queue from the page. |
| 44 | The photo goes over USB only for a `PHOTO` command that arrived over USB (ino 709-710), so a host is attached. Button and web photos pass `sendToMac=false`. |
| 45 | The current 21-character password draws at scale 2: 252 px of the 320 px screen. Redrawing every loop costs the same as the eyes' normal redraw. |
| 47 | The longest possible status text is well under 288 bytes. Finder A says it cannot be reached. |
| 56 | `MAX_SPEED` 40 is above the slider minimum of 15, and `MAX_TURN` is 40, not 0 (wifi_settings.h). |
| 60 | `aspect-ratio` only fails on iOS older than 15. Users run current phones. |
| 68 | The wheel test uses the same `Motors_Set` mapping as driving, with all `wheelSign` values +1 (car 127, 459-462), and forward driving was measured working. The trim hint matches car 128 and 143 ("+" slows the right wheels). |
| 70, 85, 86 | The Finder admits each is harmless today. `handSince` and `badSince` can only be set after 2-3 s of uptime. The AVR Wire library keeps its own receive and transmit buffers, so `handle()` cannot spoil the read in progress. |
| 78 | The ESP32 accepts both 6- and 7-byte reports: `(n != 6 && n != 7)` at ino 461. |
| 88 | SoftwareSerial sends with interrupts off (`cli()` at SoftwareSerial.cpp 436), and the receive pin D2 never gets a byte on this car. |

## Notes on some confirmations

- **Issue 3** is real (a command is removed before the car confirms it), but the radio cause cannot happen because D2 is dead. A single failed poll does not leave self-driving running: `X|0` goes out three times, and every M stop calls `autoStop`.
- **Issue 5** is real only for the "Stop self-driving" button. The red STOP also sends three drive stops, and each one ends self-driving (car 298).
- **Issue 7:** the "restored or reloaded tab" route is false, because `fetch()` requests are not replayed. A request delayed more than 3 s by TCP retransmission is still possible.
- **Issue 12:** filling the queue does not block the red STOP, because drive stops skip the queue and are always accepted (ino 418, 565). The two-phone lockout is real.
- **Issue 20:** "Self-driving" in the Mode cell (about 107 px of room at 375 px width) wraps, which moves the pad.
- **Issues 33, 43, 79 and 80 are pre-existing.** 43 is code from the old face program; 33, 79 and 80 come from Hiwonder's original car code.

## Verdict table

| # | Verdict | Reason |
|---|---|---|
| 1 | CONFIRMED | Queue and slots have no age; a stale `X|1` is delivered later |
| 2 | CONFIRMED | No STOP after the Uno timeout, so no buffer reset on S3; impact rated too high |
| 3 | CONFIRMED | Removed before confirmed; radio cause impossible; `X|0` is sent three times |
| 4 | CONFIRMED | Stop not latched; phone clocks decide who drives |
| 5 | CONFIRMED | "Stop self-driving" is one request, never retried; red STOP is safe |
| 6 | CONFIRMED | Single server worker; 5 s send timeout during the photo |
| 7 | CONFIRMED | Late TCP delivery possible; tab-replay route false |
| 8 | CONFIRMED | No bus-freeing clock pulses; 2 s recovery; `carAsked==0` sub-claim wrong |
| 9 | CONFIRMED | Priority-20 unpinned task can preempt; extremely rare |
| 10 | CONFIRMED | `end()` frees `txBuffer`; callback takes no lock; rare |
| 11 | CONFIRMED | Only the first letter is checked; needs USB |
| 12 | CONFIRMED | Two-phone cap locks others out; red STOP still works |
| 13 | CONFIRMED | Last photo can be fetched by any client |
| 14 | DISPROVED | Owner-requested; physical access already gives control |
| 15 | CONFIRMED | Queue order and release-then-Start race are real |
| 16 | CONFIRMED | STOP listens only for pointerdown; old-iOS part out of scope |
| 17 | CONFIRMED | `touch-action:none`; a swipe on an arrow drives |
| 18 | CONFIRMED | A tap on the slider track sends a value (Android) |
| 19 | CONFIRMED | Slider default 0 before the trim is known |
| 20 | CONFIRMED | Mode text "Self-driving" wraps and moves the pad |
| 21 | CONFIRMED | Shared `gripTimer`; not cleared on STOP or blur |
| 22 | CONFIRMED | Photo baseline and `photoWanted` race |
| 23 | CONFIRMED | Error path leaves old readouts showing |
| 24 | DISPROVED | `strtoull` into `uint64_t` (ino 519) |
| 25 | DISPROVED | M stop sets `testMotor=-1` (car 299, 409) |
| 26 | DISPROVED | No synchronous throw on current phones |
| 27 | CONFIRMED | No checksum; bit flips rare |
| 28 | CONFIRMED | A failed read gives 0, so the brake is off; averaging delay |
| 29 | DISPROVED | One newest-wins drive slot; no backlog possible |
| 30 | CONFIRMED | No source priority (USB only in practice) |
| 31 | CONFIRMED | SoftwareSerial sends block the loop; R line now every second |
| 32 | CONFIRMED | Leading '$' runs a half-received command |
| 33 | CONFIRMED | Pre-existing; a newline before a command drops it |
| 34 | CONFIRMED | Gesture can arm self-driving unintentionally |
| 35 | CONFIRMED | Self-driving ignores link loss for up to 3 min |
| 36 | CONFIRMED | Unlocked fields; age can briefly be negative |
| 37 | CONFIRMED | Rare wrap discards a fresh command |
| 38 | CONFIRMED | Loop waits on `jpgLock`; `delay(2500)` |
| 39 | CONFIRMED | 49.7-day wrap; cosmetic |
| 40 | CONFIRMED | Too-long value falls back to angle 90 |
| 41 | CONFIRMED | Return values ignored |
| 42 | CONFIRMED | Duplicate and partial queuing |
| 43 | CONFIRMED | Pre-existing unchecked allocations |
| 44 | DISPROVED | USB photo only after a USB command |
| 45 | DISPROVED | 21-character password fits at scale 2 |
| 46 | CONFIRMED | About 800 ms worst-case run-on |
| 47 | DISPROVED | Buffer cannot overflow |
| 48 | CONFIRMED | `kick()` does nothing during a `/s` call; up to 60 ms lag |
| 49 | CONFIRMED | STOP drops queued one-offs |
| 50 | CONFIRMED | Settings sent once, lost silently |
| 51 | CONFIRMED | Unknown avoid state; first tap sends "on" |
| 52 | CONFIRMED | Light and gripper never read back |
| 53 | CONFIRMED | 1.5 s timer clears `trimTouched` mid-drag |
| 54 | CONFIRMED | Photo display gaps |
| 55 | CONFIRMED | Speed fixed at press |
| 56 | DISPROVED | `MAX_SPEED` and `MAX_TURN` are 40 |
| 57 | CONFIRMED | Misleading status text |
| 58 | CONFIRMED | Pointer capture stops `pointerleave` |
| 59 | CONFIRMED | Start silently ignored while a button is held |
| 60 | DISPROVED | Modern iOS only |
| 61 | CONFIRMED | Zoom disabled (Android honours it) |
| 62 | CONFIRMED | No `aria-pressed`; buttons not keyboard-usable |
| 63 | CONFIRMED | Wording |
| 64 | CONFIRMED | Only the watchdog stops the car on reload |
| 65 | CONFIRMED | Several pumps run |
| 66 | CONFIRMED | +-90 servo end stop |
| 67 | CONFIRMED | Wraps, as in issue 20 |
| 68 | DISPROVED | Same motor mapping as driving; hint matches car 128/143 |
| 69 | CONFIRMED | Background polling continues |
| 70 | DISPROVED | No effect today |
| 71 | CONFIRMED | Countdown can start with the wheels still moving |
| 72 | CONFIRMED | Over 4000 mm counts as invalid; self-driving stops |
| 73 | CONFIRMED | Pre-existing partial read |
| 74 | CONFIRMED | 0x00 answers reset `linkMiss` |
| 75 | CONFIRMED | `endTransmission` result ignored |
| 76 | CONFIRMED | Wi-Fi bytes in the R diagnostic |
| 77 | CONFIRMED | `build/` hex 18:28, source 18:55 |
| 78 | DISPROVED | ESP32 accepts 6 or 7 bytes (ino 461) |
| 79 | CONFIRMED | Pre-existing; 5 V pull-ups |
| 80 | CONFIRMED | Pre-existing; actually 50 Hz |
| 81 | CONFIRMED | `update` read waits about 3.3 ms; wear claim overstated |
| 82 | CONFIRMED | 8-bit truncation from USB |
| 83 | CONFIRMED | Backs up blind |
| 84 | CONFIRMED | Battery checked only at the start |
| 85 | DISPROVED | Cannot be set at millis 0 |
| 86 | DISPROVED | Separate Wire buffers; harmless |
| 87 | CONFIRMED | Wheel test has no brake |
| 88 | DISPROVED | `cli()` during sends; no receive bytes |
| 89 | CONFIRMED | Setting request widens the gap between "go"s |
| 90 | CONFIRMED | LRU purge rare but possible |

Adversary's claimed score: 36 (5 medium + 11 low disprovals).
