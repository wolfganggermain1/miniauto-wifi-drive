# Referee report, round 1: 70 real (1 CRITICAL, 11 MEDIUM, 58 LOW), 20 false positives

False positives: 14, 24, 25, 26, 29, 39, 44, 45, 47, 56, 60, 68, 70, 74, 75, 78, 81, 85, 86, 88.

## CRITICAL
- **4. A STOP from a second phone is not latched.** ino 513-525, 565-566; page 158, 227-230. All phones share one `lastSeq`, and a stop just becomes the newest value in the drive slot. If the pupil's phone has the higher numbers its next "go" overwrites the teacher's STOP within 150 ms; if the teacher's are higher the pupil's presses are refused silently for 3 s, then a still-held button drives again. Fix direction: latch a stop on the ESP32 (refuse "go" from every phone until the button is released and pressed again); give each phone its own number sequence.

## MEDIUM
- **1. One-off commands and setting slots never expire.** ino 396-407, 422-432, 626-631. Fix: timestamp each queued item and drop it after about 1 s; make `X|0` clear any waiting `X|1`; refuse `X|1` while the link is down.
- **2. The car can get a stale answer after an aborted read.** ino 441 with core esp32-hal-i2c-slave.c (send buffer cleared only on STOP on the S3). Fix: clear the send buffer before every answer, or add a frame counter the car checks.
- **5. "Stop self-driving" is one request, never retried.** page 225-226, 286. Fix: send `/x?on=0` until it succeeds or the status shows self-driving off.
- **6. A photo download blocks the web server.** ino 612-624; page 196. Fix: shorten the send timeout and fetch the photo only from the pump.
- **8. A mid-byte abort can hang the shared I2C bus for about 2 s.** car 392 vs ino 412-444, 482-492. Fix: recover faster in `linkWatch`; keep the answer short/ready; the frozen timeout call stays.
- **17. A scroll swipe on the pad drives the car.** page 28-29. Fix: allow vertical panning outside the pad; require a short hold / no movement before a pad press counts.
- **20. The pad jumps when the Mode text wraps.** page 23, 73. Fix: fixed-height single-line readouts.
- **28. The avoid brake fails open and reacts late.** Ultrasound.cpp 98 with car 454; car 414. Fix: treat a failed read as "brake" when avoid is on (the lag is pre-existing).
- **32. A leading `$` runs a half-received frame.** car 374-376, 394-397. Fix: empty `rxLink` at the start of each poll so only complete frames from one read are run.
- **34. The hand gesture can start self-driving by accident** [PRE-EXISTING]. car 198-216.
- **35. Self-driving ignores link loss** [PRE-EXISTING]. car 276, 235. Fix direction: when self-driving was started by `X|1`, stop it if no poll succeeds for about 1-2 s; hand-started self-driving unchanged.

## LOW (real)
3, 7, 9, 10, 11, 12, 13, 15, 16, 18, 19, 21, 22, 23, 27, 30, 31, 33 [pre], 36, 37, 38, 40, 41, 42, 43 [pre], 46, 48, 49, 50, 51, 52, 53, 54, 55, 57, 58, 59, 61, 62, 63, 64, 65, 66, 67, 69, 71 [pre], 72 [pre], 73 [pre], 76, 77, 79 [pre], 80 [pre], 82 [pre], 83 [pre], 84 [pre], 87 [pre], 89, 90.
(See merged_finder_report.md for what each number is; the referee's fix directions for the lows are in the session notes.)
