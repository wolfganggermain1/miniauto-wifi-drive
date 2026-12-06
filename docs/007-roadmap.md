# 007 Roadmap

Where the project stands on 5 December 2026, and what comes next.

> **On the `follow-line` branch** this page was brought up to 6 December 2026: see
> "Built and reviewed, waiting for the car" below.

## Done

- The car program: safe remote control, watchdog, avoid brake, wheel test, trim,
  self-driving started by hand or by command.
- The face on the screen module: eyes, touch, photos.
- A control panel on a Mac, over USB.
- Finding out what the module's cable carries (`link_probe`).
- Driving from a phone over the module's own Wi-Fi, with everything the Mac panel did.
- The Wi-Fi details on the screen when it is tapped.
- A three-round code review before the phone build went onto the car.
- The gripper twitch found and fixed.

## Being built now

**Line following.** A line sensor is plugged into one of the car's sensor ports. The
plan: a "Follow line" button on the phone page, so the car follows a line on the
floor, built with the same safety thinking as self-driving. The first step is to
find the sensor on the bus: its address and what it sends have not been confirmed
yet. Like every change to the car, it goes through a review before it is loaded.

*(6 December 2026: this is now written and reviewed. See the next section. The
sensor's address is still not confirmed on the car.)*

## Built and reviewed, waiting for the car

On the `follow-line` branch. Not on `main`, not on the car. The whole story is in
[009](009-follow-line-and-new-page.md).

- **Follow line.** One button on the phone page. Three beeps, then the car follows a
  black line slowly. It stops for something in front, at the end of the line, when
  the line is lost, when lifted, after 3 minutes, and when the phone goes away.
- **The redesigned phone page.** A STOP bar fixed at the bottom, a large state strip
  at the top, − and + beside the sliders, and a sideways layout. Every control of the
  old page is still there.
- **Tests that run on a computer**, in `tools/page-tests/` and `tools/host-sim/`.

It passed three review rounds ([008](008-review-record.md)). **Nothing has been
loaded or tried on the car.** What has to happen first, in order:

1. The bench checks in [005](005-safety-and-testing.md), section E: sensor test,
   wheels in the air, table edge, the page on real phones, then the floor.
2. Only when those pass does the branch go to `main`.

Known limits and open tuning, all waiting for the car:

- **The sensor facts are unconfirmed:** address `0x78`, register 1, which bit is
  which probe, and whether 1 means black.
- **`LINE_SIDE`:** 1 or -1, depending on which way round the sensor is fitted.
- **The 0.3 s all-dark limit (`LINE_ALL_MS`):** long enough for a crossing, short
  enough for a table edge. To be measured, never raised past what the edge check allows.
- **The speeds:** 28 % straight, 20 % steering, turns 14 and 30. First values.
- **The 20 cm / 30 cm obstacle distances and the 1 s wait** against a real foot.
- **Safari and real phones** for the new page.

## Still to check on the real car

The list is in [005](005-safety-and-testing.md), under "Not checked yet". The main
ones: two or more phones at once, STOP from a second phone, and the floor checks
with the reviewed build.

## Ideas, not started

Nobody has promised these. They are here so the next person does not start from zero.

- **Our own sensor driver.** `Ultrasound.cpp` is Hiwonder's file. A small driver of
  our own (two bytes of distance, six of colour) would make the whole car program
  ours, and could fix the filter problem noted in [005](005-safety-and-testing.md).
- **Show the camera on the phone while driving.** Today the page takes single photos.
  Live video would need care: the module's network connections are all in use
  (see [004](004-how-it-works.md)).
- **A second sensor for reversing.** The car is blind behind and to the sides.
- **A working Bluetooth radio.** Ours cannot receive. The car program is ready for
  one: it already listens on D2.
- **Lessons.** Short classroom tasks built on the car: read the distance sensor,
  change the self-driving rules, add a new button to the page.

## Small things to tidy

Noticed while these documents were checked against the code. The code was left
alone, because it is the reviewed version that is on the car.

- Three comments are out of date. `robot_wifi.ino` says a waiting start is dropped
  after 1.5 s (it is 0.6 s). `car_control.ino` says the hand signal is 2 to 8 cm (it
  is anything closer than 8 cm). `control_panel/server.py` says it can only be
  reached from the Mac (with `--phone` it listens on the Wi-Fi).
- `control_panel/start.sh` does not pass options on to `server.py`.
- The Mac panel has no speed cap of its own.
- On the `follow-line` branch, a comment at the top of `page.h` and of the two
  programs still calls the code "merged copy" and "line-follow branch". They were
  left as reviewed.

## How to add a feature safely

1. Read [004](004-how-it-works.md) for the part you are touching.
2. Add; do not replace. Everything that works today keeps working.
3. Have the change reviewed before it goes onto the car.
4. Bench, then wheels in the air, then floor ([005](005-safety-and-testing.md)).
5. Write down what you checked and what you did not.

The full rules are in [CONTRIBUTING.md](../CONTRIBUTING.md).
