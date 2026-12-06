# 009 Follow line and the new phone page

> **This is not on the car yet.** The code on the `follow-line` branch has been
> reviewed three times and tested on a computer. It has **not** been loaded onto
> either board. Nothing in it has been tried on the car, on a real phone or in
> Safari. `main` is what is on the car. Read this page as "what the code is written
> to do", and do the bench checks before you trust any of it.

Written 6 December 2026.

## What the branch adds

Two things, built together because they share the phone page.

**1. Follow line.** One new button. The car follows a black line on a light floor,
slowly, using the 4-probe line sensor plugged into one of the car's sensor ports.

**2. A redesigned phone page.** Same controls, laid out so that stopping is easier:

- a red **STOP bar** fixed to the bottom of the screen, always under the thumb;
- a **state strip** at the top that says in large words what the car is doing;
- **− and +** buttons beside the Speed and Drive straight sliders;
- a **sideways layout** for a phone held in landscape.

Nothing was taken away. Every button, reading and message of the old page is still
there, the old STOP in the middle of the arrows included. Three labels changed:
"Avoid brake" now reads "Brake at walls", "Gripper" reads "Claw", and "Turn
left/right" reads "Spin left/right". The Mac panel, the face, the hand signal and
self-driving are untouched.

<img src="images/new-page-ready.png" width="270" alt="The new page: a green Ready strip at the top, the arrows, the Follow line button between the two self-driving buttons, and a red STOP bar across the bottom">

*The new page, ready. (All pictures here are from a computer, with a pretend car and
example readings. None is from a phone.)*

## How to use Follow line

1. Put down a track: black tape on a light floor. Keep it away from stairs, table
   edges and anything the car should not reach.
2. Put the car on the line, pointing along it, with more than 30 cm clear in front.
3. Tap **Follow line**. The car stands still and beeps three times, a second apart.
   Then a higher beep, and it sets off.
4. To stop it: tap **Follow line** again, or press either red **STOP**. Holding any
   arrow also takes over.

<img src="images/new-page-following.png" width="270" alt="The page while following: a teal strip saying Following the line, Press STOP to end it">
<img src="images/new-page-something-in-the-way.png" width="270" alt="The page after a run ended: an amber strip saying Something is in the way">

*Following, and after a run that ended because something was in front.*

It stops by itself, and the strip says why:

| The strip says | It means |
|---|---|
| End of the line. | All four probes saw dark for 0.3 s: an end mark across the track, or the car was lifted. |
| Line lost. Put the car on the line. | No proper line under the car for a second, or none at the start. |
| Something is in the way. | Something stayed closer than 20 cm in front for a second. |
| The distance sensor sees nothing. | The front sensor gave no reading for 0.6 s. |
| Line sensor not found. | The line sensor did not answer. |
| Battery is low. | Below 6.8 V at the start. |
| Three minutes are up. | A run lasts 3 minutes at most. |
| The car lost the Wi-Fi link. | The screen module stopped answering the car. |

A run started from a phone also stops about 5 seconds after the last phone has gone
(page closed, phone locked, out of range), the same as self-driving.

<img src="images/new-page-following-landscape.png" width="480" alt="The page held sideways: arrows on the left, the strip and the mode buttons on the right, the STOP bar across the bottom">

*Held sideways.*

The exact rules, every number and every message between the boards are in
[004](004-how-it-works.md), under "Follow line".

## What has been reviewed and tested

| What | Result |
|---|---|
| Review, round 1 | 59 points raised, 31 real: 1 critical, 6 medium, 24 low. All fixed but one left for the bench. |
| Review, round 2 | 19 points raised, 12 real: 2 medium, 10 low. Fixed (one low point in part). |
| A final independent check | 3 low side effects. Fixed. |
| Both programs build | Yes. |
| The page in headless Chromium against a pretend car | 624 checks, 0 failed. |
| The car program against a pretend sensor bus and clock | 114 checks, 0 failed. |
| The module's decision code on a computer | 33 checks, 0 failed. |

The review is written up in [008](008-review-record.md). The tests are in
[`tools/page-tests/`](../tools/page-tests/) and [`tools/host-sim/`](../tools/host-sim/),
each with a README that says how to run it.

## What has NOT been tested

Be clear about this before the car goes near a child with this code on it.

- **Nothing has been loaded onto either board.** No part of this has run on the car.
- **The line sensor is unconfirmed.** Its address (`0x78`), its register (1) and
  which bit is which probe come from Hiwonder's lesson material. They have not been
  read back from this car's sensor.
- **No real phone.** The page has been driven by a test program in Chromium on a
  computer. Not by a finger, not in Safari, not over the car's own Wi-Fi.
- **No real timing.** The tests use a pretend clock and a pretend bus. Whether the
  car turns the right way, holds the line through a corner, crosses a crossing, or
  stops before a table edge is not known.
- **The module's new code** has run on a computer, one function at a time. Not in
  its real tasks, with its real web server.

A pass from the review means "nothing known is wrong". It does not mean "it works".

## How to try it

Follow the project's order: bench first, wheels in the air second, floor last. Have
an adult within reach of the car's switch throughout.

1. **Get the branch:** `git fetch`, then `git checkout follow-line`.
2. **Build and load both programs** exactly as in
   [003](003-build-and-flash.md). Battery **off** for both uploads. Both boards need
   the new program: `car_control` on the Uno and `robot_wifi` on the screen module.
   Your own `wifi_settings.h` works as it is; there is no new setting.
3. **Do the checks in [005](005-safety-and-testing.md), section E, in order:**
   - E1: the sensor test. Type `L|2$` on the Uno's USB cable and slide tape under
     each probe. Nothing moves in this test. If the sensor does not answer, stop.
   - E2: wheels in the air. Start, steering, line lost, a hand in front, all dark,
     lifted.
   - E3: the table-edge check, with a hand ready under the edge.
   - E4: the page on a real phone, wheels still in the air. Every old control again.
   - E5: the floor.
4. **Write down what the car did** in the table in 005, pass or fail.

To go back: `git checkout main` and load both programs again. `main` is the tested
build.

If the car steers away from the line, the sensor is fitted the other way round: set
`LINE_SIDE` to -1 in `car_control.ino`. That, the speeds and the 0.3 s all-dark time
are the things most likely to need tuning. They are listed in [007](007-roadmap.md).
Any change to them is a change to the car program: review, then bench, as always.

## Mixing old and new programs

The two boards are meant to be loaded together. If only one is:

- **New car program, old module program:** driving works as before. The module does
  not know `/l`, so there is no Follow line from the phone; `L|1$` on the car's USB
  cable still starts it. The old module ignores the car's new 3-byte message.
- **Old car program, new module program:** the page shows the Follow line button. A
  tap is passed on and the old car program ignores it. After 3 seconds the page says
  "Follow line did not start. Tap again."

Both cases were reasoned from the code and tried against the pretend car only.
