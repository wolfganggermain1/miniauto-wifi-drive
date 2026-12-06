# Follow line and the new page: review round 1

6 December 2026. Target: the `follow-line` change to `car_control/car_control.ino`
("car"), `robot_wifi/robot_wifi.ino` ("ino") and `robot_wifi/page.h` ("page"), before
any of it was loaded. This is a summary written from the three finders' reports, the
adversary's report, the referee's ruling and the fix report. The numbers (A = car,
B = ino, C = page) are the ones used in the code comments (`review fix A1` and so on).

Nothing was flashed and no serial port was opened during the review.

## Counts

Three finders raised **59** points. The referee ruled:

| Ruling | Count |
|---|---|
| Real, critical | 1 |
| Real, medium | 6 |
| Real, low | 24 |
| True, but about the tests or the documents (follow-ups) | 5 |
| False alarm (5 of them repeats of another point) | 23 |

## Critical

- **C1. Another stop request could sit ahead of the red STOP.** The change added
  "stop Follow line" (`/l?on=0`) as a second urgent request. The page retried the
  first urgent request up to 60 times before the next, so a failing `/l?on=0` (for
  example with an older module that has no `/l`) could hold the STOP back for
  7 to 50 seconds while the car moved. **Fixed:** `/stop` always goes to the front of
  the list with a fresh count of tries and cuts short whatever request is in flight.
  Once it is answered, a waiting `/x?on=0` or `/l?on=0` is dropped, because the
  module's `/stop` ends both modes.

## Medium

| # | Found | Fix |
|---|---|---|
| A1 | Follow line never looked at the distance sensor. With the avoid brake off (as it is at switch-on) it would drive into things. | A distance reading under 20 cm stops the wheels at once, avoid brake on or off. Not clear past 30 cm within 1 s: the run ends. No distance reading: wheels still; none for 0.6 s: the run ends. No start with something in front. |
| A6 | At a right-angle corner (three probes on one side) the car forgot which side the line was on, stood still and ended with "line lost". | The side the outer probe saw is kept, so it turns that way after the overshoot. |
| C2 | A red "Stopped." stayed on the strip while a child was already driving again. | Pressing an arrow clears a stop confirmation, unless that STOP is still on its way. |
| C3 | The page said "Stopped." when the module had answered but the car was not answering the module. | It says "STOP not confirmed: use the car's switch." |
| C4 | "Could not reach the car" stayed red for the rest of the session. | It gives way to the live state as soon as the car answers again. |
| C5 | Held sideways on a narrow phone the page was wider than the screen, and some buttons could not be reached. | The two columns can shrink. Checked at 568x320, 640x360 and 667x375. |

## Low

**Car**

| # | Found | Fix |
|---|---|---|
| A2 | With the avoid brake holding the car, the turn was still applied, and the two outer probes alone counted as "line seen". | The hold covers the turn. The two outer probes alone no longer count as seen. |
| A4 | With all four probes dark the car drove at full line speed for the 0.3 s. | Never at line speed. (Round 1 made it stand still; round 2 changed that to slow and straight, see R2.) |
| A5 | A failed sensor read looked like "no line" and made the car spin. | A failed read holds the wheels for that moment. Six in one second end the run. |
| A8 | A comment gave the worst bus time of a line read as 3 ms. It is about 6 ms. | Comment corrected. The bus time limit itself was not touched. |
| A9 | The kept stop code running out after 5 s was not printed. | It is printed. |
| A10 | Every start printed `L 1 ----`, which the bench guide reads as "no sensor". | The start line is printed after the first read. |
| A11 | A low battery, an end mark and a stop command all looked the same. | A reason number, sent to the module in a separate 3-byte `Y` write and printed as a word. |
| A13 | Follow line moved after one beep and one second. Self-driving gives three. | Three beeps over three seconds, standing still. |
| A15 | The 60-second limit on the sensor test was not checked while following. | It is. |
| A20 | The 0.3 s all-dark time is a time, and a crossing is a distance. | **Left for the bench.** It needs real tape and the real car. See "Left for the bench" below. |

**Module**

| # | Found | Fix |
|---|---|---|
| B1 | "Stop self-driving" did not cancel a waiting "start Follow line". | A stop of either mode cancels a waiting start of the other. |
| B2 | The 5-second phone rule also ended a run started on the car's USB cable, so a bench step could not pass. | The rule applies only to a run started over the link (the car says so in the `Y` write). With no fresh `Y` write it applies to every run, as before. |
| B12, B13 | Two comments still described the old hand-over order and flag bits. | Brought up to date. |
| B15 | `MON 1` did not show the Follow line state. | It shows `line=` and `why=`. |

**Page**

| # | Found | Fix |
|---|---|---|
| C6 | With another phone driving, the strip said green "Ready". | The module adds `drv`; the strip says "Another phone is driving / STOP still works." |
| C9 | A start the car never took went back to "Tap to start" with no word. | "Follow line did not start. Tap again." after 3 s. |
| C10 | A stop code kept from the run before could show "Line lost" for a run that never began. | A stop message is shown only for a run the page saw begin (`lrun`). |
| C11 | A module restart showed "STOP was pressed." on every phone. | "The car's Wi-Fi restarted. Press again." |
| C12 | In landscape, on a browser without the `svh` unit, the arrows could collapse. | A plain size first; the `svh` size only where it is supported. |
| C14 | Some messages were cut off at 320 px. | The strip's second line and the photo message may take two lines, in a fixed height. |
| C15 | "Car connected" was in practice never shown. | The Ready state says "Car connected. Hold an arrow to drive. Let go to stop." |
| C16 | The strip was rewritten twice a second, which a screen reader may read out again and again. | It is written only when its text changes. |
| C18 | The arrows and the photo frame used features missing on old iPhones. | Fallbacks added for both. |

## Follow-ups (true, about tests and documents)

- **A18, B14.** docs/004 and docs/005 did not describe Follow line. Done on this
  branch (CONTRIBUTING, step 7).
- **C20, C21, C22.** The page tests skipped narrow landscape, used the mouse instead
  of touch, and the pretend module started a run at once. All three added.
- **C23.** The author's notes claimed the page's safety code was the original's "line
  for line". It was not: the stop handling had changed. The claim was withdrawn and
  the differences listed.

## False alarms

A3, A7, A12, A14, A16, A17, A19, A21, B3, B4, B5, B6, B7, B8, B9, B10, B11, B14, C7,
C8, C13, C17, C19. Mostly: behaviour copied on purpose from self-driving, outcomes
that fail safe with only the label in doubt, and repeats of a point already counted.

## Left for the bench

- **A20.** Whether 0.3 s is long enough for a crossing and short enough for a table
  edge can only be measured. [005](../005-safety-and-testing.md), check E3.
- Everything else the review could not prove from the code: the sensor's address and
  bit order, the steering on a real track, the obstacle stop against a real foot.

## Tests after the fixes

Car program on a computer: 88 checks, all passed. Page in headless Chromium against a
pretend module: 552 checks, all passed. The new page checks were also run against
the page as it was before the fixes: 22 of 40 failed there, so they do catch the
faults. The module's new code was built and read, not run (round 2 called that out).
