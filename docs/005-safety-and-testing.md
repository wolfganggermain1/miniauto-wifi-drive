# 005 Safety and testing

Children are around this car. This page is the list of what keeps them safe, how to
check it, and what has and has not been checked so far.

> **On the `follow-line` branch.** This copy adds the rules and checks for Follow line
> and the new phone page. That code has been reviewed and tested on a computer only.
> **None of its checks has been done on the car.** They are listed apart, under
> "Follow line and the new page: checks", each marked NOT DONE YET.

## Before anyone drives

1. **Wheels in the air** for the first run after any change to the code or the wiring.
2. **Low speed.** The phone page is capped at 40 % (`MAX_SPEED`). Keep it low.
3. **An adult within reach of the switch.** The switch on the car always stops it.
4. **Clear floor.** The sensor looks forward only. It does not see things beside or
   behind the car, small things on the floor, or a drop such as a step.
5. **Battery off for uploads.** If an upload failed, no driving until one succeeds.
6. **Drive from the phone page.** The limits below protect the phone page. The Mac
   control panel is not held to them: its speed slider goes to 100 %.

## What the code does for safety

These rules cover **phones on the car's Wi-Fi**. What they do not cover is listed
under "Known limits" further down.

| Rule | How |
|---|---|
| Driven by hand, the car moves only while a button is held. | The page repeats the command every 0.15 s. The module passes it on once, and only if it is less than 0.15 s old. The car stops if no drive command arrives for 0.5 s. |
| Letting go stops it. | The page sends a stop three times. Even if all are lost, the 0.5 s watchdog stops the wheels. |
| Closing the page, locking the phone or losing Wi-Fi stops it. | Hand driving stops in about half a second (no fresh command, no movement). Phone-started self-driving stops about 5 s later. Self-driving started by hand at the car carries on, for 3 minutes at most. |
| The red STOP wins over every phone. | It works from any phone and is handed to the car three times. The page repeats it until the module answers; after 60 tries (under a minute) it gives up and says to use the switch. |
| After a STOP, no press carries on. | Every phone must let go and press again before it can drive, test a wheel or start self-driving (the STOP count, see [004](004-how-it-works.md)). |
| Only one phone drives. | While one phone holds a button, another phone's driving is ignored. Its STOP is not. |
| A quick swipe does not drive. | A press counts only after 90 ms in which the finger has moved no more than 14 px. |
| Nothing old reaches the car. | No queue. A command that could not be handed over in time is dropped. |
| Self-driving warns first. | Three beeps over three seconds, standing still, before it moves. |
| Self-driving is slow and short. | 35 % forward, 30 % backing up, 45 % turning on the spot. 3 minutes at most. It will not start below 6.8 V. |
| Self-driving stops when it cannot see. | No usable sensor reading for 0.6 s ends it. |
| Phone-started self-driving needs a phone. | It stops 5 s after the last phone has gone, and if the module restarts or goes quiet. |
| Driving by hand takes over. | Any drive command ends self-driving. |
| The avoid brake fails safe. | With it on, no reading from the sensor counts as "brake". |
| Speed is capped in the module. | Whatever a phone asks for is cut to `MAX_SPEED`. |
| The Wi-Fi is closed. | WPA2 with your own password, at most 4 phones, no internet. |
| The camera is off unless a photo is being taken. The microphone is never read. | `robot_wifi` switches the camera on for one photo, then off. |

**Added on the `follow-line` branch (written and reviewed, not yet seen on the car):**

| Rule | How |
|---|---|
| Follow line warns first. | Three beeps over three seconds, standing still, before it moves. |
| Follow line is slow and short. | 28 % straight, 20 % steering, no wheel above 34 %. 3 minutes at most. It will not start below 6.8 V. |
| Follow line stops for something in front. | Avoid brake on or off: closer than 20 cm stops the wheels at once, turn included. Still not clear past 30 cm after 1 s: the run ends, so it never drives off later by surprise. It will not start with something in front. |
| Follow line stops when it cannot see ahead. | No distance reading: the wheels stop at once. None for 0.6 s: the run ends. |
| Follow line stops when it loses the line. | No proper line for 1 s, or the line sensor silent for 0.3 s or failing again and again: it ends. A failed read never makes it turn. |
| Follow line stops at an end mark, when lifted, and at an edge. | All four probes dark: straight on at 20 %, no turn, for at most 0.3 s, then it ends. A lifted car's wheels turn slowly for at most 0.3 s. Dark that flickers ends as "line lost" within about a second. |
| Phone-started Follow line needs a phone. | It stops 5 s after the last phone has gone, and if the module goes quiet for about a second. |
| Driving by hand takes over from Follow line too. | Any drive command ends self-driving and Follow line. The red STOP ends both. Starting one mode ends the other. |
| STOP is always the next thing the page sends. | A STOP goes to the front, cuts short whatever request is in flight, and no other stop request can sit ahead of it. |
| The page does not say "Stopped." unless the car was answering. | If the module took the STOP but the car is not answering it: "STOP not confirmed: use the car's switch." |

One thing to know: tapping the module's screen shows the Wi-Fi password for 10
seconds, so anyone standing at the car can join. That was asked for. If you do not
want it, that is the place to change.

## The checks

### A. Bench: battery off, nothing can move

Both USB cables in. See [003, step 6](003-build-and-flash.md).

- [ ] `STATUS` shows `wifi=1` and `i2c=1`.
- [ ] `car_asked` rises by about 20 a second, `reports` by about 4 a second.
- [ ] `CAR A|1`, then `STATUS` shows `avoid=1`. `CAR A|0` puts it back.

### B. Wheels in the air, battery on

Join the Wi-Fi and open the page. It should say **Car connected**.

- [ ] Wheel test (under Set-up): each button turns the wheel it names.
- [ ] Up arrow: all four wheels roll forward. Turn left: left wheels back, right forward.
- [ ] Hold the up arrow, then let go: the wheels stop at once.
- [ ] Hold the up arrow, then lock the phone: the wheels stop within a second.
- [ ] Red STOP while holding an arrow: the wheels stop, and holding on does nothing
      until you let go and press again.
- [ ] Start self-driving: three beeps, then the wheels turn. Close the page or lock
      the phone: the wheels stop about 5 seconds later.
- [ ] With the page closed, hold a hand close to the sensor for 2 seconds and take it
      away: three beeps, the wheels turn, and they keep turning. Open the page and
      press STOP to end it.
- [ ] Avoid brake on, hold the up arrow, put a hand 10 cm in front of the sensor:
      the wheels stop and the car beeps.
- [ ] Gripper: Open, Close and Centre move it smoothly, with no twitching.

### C. On the floor

Clear space, an adult at the switch.

- [ ] Drive each direction slowly. Forward is toward the sensor end.
- [ ] If it curves when driving straight, set the trim (Set-up, "Drive straight").
- [ ] Self-driving: it turns away from a wall and from a foot put in front of it.

### D. With more than one phone

- [ ] A second phone's arrows do nothing while the first holds a button.
- [ ] A second phone's STOP stops the car while the first is holding.
- [ ] A photo being taken on one phone does not delay STOP on another.

### E. Follow line and the new page: checks

**Every check in this section is NOT DONE YET.** Nothing here has been tried on the
car, on a real phone or in Safari. Do them in this order. Stop at the first one that
fails and write down what the car did.

The distance sensor matters in Follow line. With less than 30 cm clear in front, or
with the sensor pointing at nothing it can read, the wheels will not turn. Point the
car at open space, more than 30 cm clear.

**E1. The line sensor, before anything drives.** Wheels off the ground. USB cable to
the Uno, serial monitor at 9600.

- [ ] NOT DONE YET. Send `L|2$`. `L 0 xxxx` comes four times a second. `----` means
      nothing answers at `0x78`: stop here and check the plug and the address.
- [ ] NOT DONE YET. Slide black tape under each probe in turn. The matching digit
      becomes 1, the left probe first. All 0 on white. All 1 held in the air. If left
      and right are swapped, set `LINE_SIDE = -1`. If the digits are the wrong way up
      or dead, turn the small screw on the sensor.

**E2. Wheels in the air.** Prop the car on a block so the wheels turn freely but the
sensor still sits a few millimetres above a white sheet, with a strip of tape under
the two middle probes. Clear space in front.

- [ ] NOT DONE YET. Send `L|1$` on the Uno's USB cable. `L 1 0110`, three beeps a
      second apart with the wheels still, a high beep, then the wheels turn forward.
- [ ] NOT DONE YET. Move the tape left: the wheels try to turn the car left. Move it
      right: right.
- [ ] NOT DONE YET. Pull the tape away: forward drive stops at once, and after 1 s
      `L 3 0000 lost`. `L|0$` or `M|90|0|0$` stops it at any time.
- [ ] NOT DONE YET. Start again. Hold a hand 10 cm in front of the distance sensor:
      the wheels stop at once, turning too. Take it away within a second: it carries
      on. Leave it there: after about 1 s `L 0 xxxx blocked`, and it does not move when
      the hand goes.
- [ ] NOT DONE YET. Start again. Unplug the distance sensor: the wheels stop, and
      `L 0 xxxx blind` comes within about 0.6 s.
- [ ] NOT DONE YET. Start again. Slide tape across all four probes: the wheels go
      straight on slowly, no turn, and stop after about 0.3 s with `L 0 1111 end`.
- [ ] NOT DONE YET. Start again. Lift the propped car so the sensor sees nothing: the
      wheels turn slowly for at most 0.3 s, then stop.

**E3. Table edge.** Only after E2 has passed. An adult's hand ready under the edge.
The car on a line that runs to the edge of a table.

- [ ] NOT DONE YET. It stops before its front wheels reach the edge. Measure how far
      it travels after all four probes go dark. Do not put the car on a table for any
      other reason until this has passed.
- [ ] NOT DONE YET. A crossing taped across the track: write down whether the car
      passes it or stops on it with `end`. Either is safe.

Change `LINE_ALL_MS` only on the strength of these two measurements, and never above
what the edge check allows.

**E4. The page, on a real phone, wheels in the air.**

- [ ] NOT DONE YET. The page opens. The strip goes green, "Ready", with "Car
      connected". The STOP bar is at the bottom and stays there while scrolling.
- [ ] NOT DONE YET. Hold an arrow: "You are driving", the wheels turn. Let go: they
      stop. Nothing on the page moves.
- [ ] NOT DONE YET. Every check in section B again with this build: the old controls
      must all still work from the new page.
- [ ] NOT DONE YET. Tap Follow line with the car on the tape: "Starting…", three
      beeps, then "Following the line" and the wheels turn. Tap it again: they stop,
      "Line following stopped.".
- [ ] NOT DONE YET. Start it again and press the bottom STOP: the wheels stop,
      "Stopped.". Again with the STOP in the middle of the arrows.
- [ ] NOT DONE YET. Start it with no tape: "Line lost. Put the car on the line.".
      With the line sensor unplugged: "Line sensor not found.". With a hand in front:
      "Something is in the way.".
- [ ] NOT DONE YET. Start self-driving, then tap Follow line: self-driving ends and
      the line check starts. Only one button is lit. Then the other way round.
- [ ] NOT DONE YET. Follow line started from the phone, then lock the phone: the
      wheels stop about 5 seconds later.
- [ ] NOT DONE YET. While following, switch the car off: the strip goes red, "No car".
- [ ] NOT DONE YET. On the smallest phone to hand, with the browser's bars showing:
      the three mode buttons are fully above the STOP bar. Held sideways: arrows on
      the left, nothing cut off.
- [ ] NOT DONE YET. The same on an iPhone (Safari) and on an Android phone.

**E5. On the floor.** Clear space, an adult at the switch, started from the phone.

- [ ] NOT DONE YET. On a taped track it follows a curve and a right-angle corner, and
      stops at the end mark with "End of the line.".
- [ ] NOT DONE YET. It stops for a foot put on the line in front of it.

## What has been checked, and what has not

Honest state on 5 December 2026.

**Checked on the real car**

| What | Result |
|---|---|
| A. Bench: polling, readings, round trips | Car asked 20 times a second; 40 of 40 commands arrived; avoid and trim read back. After the gripper fix: 10 of 10 round trips, 19.7 asks a second. |
| A. Bench: start and stop through the link | Start gave the 3.0 s countdown; stop arrived within 0.1 s. |
| B. Wheel directions | Passed after the motor plugs were put right (see [006](006-troubleshooting.md)). |
| B. Let go: wheels stop at once | Passed. |
| B. Phone-started self-driving stops about 5 s after the page is closed | Passed. |
| B. Hand-started self-driving keeps going with the page closed | Passed. |
| B. Gripper moves without twitching | Passed after the fix (see [008](008-review-record.md)). |
| C. Driving on the floor from a phone | Done with the first, simple Wi-Fi build, before the review. The reviewed build has so far only been run with the wheels in the air. |

**Not checked yet**

- Everything in D: two phones, STOP from the second phone, a photo on one while the
  other presses STOP, four phones at once.
- "Car connected" on both an iPhone and an Android phone. (This proves the page can
  read the command answers from port 81.)
- Restarting the module during a phone-started run, and during a hand-started run.
- Start tapped while the car is off, then the car switched on: nothing must move.
- The avoid brake check in B, and the floor checks in C, with the reviewed build.
- Whether the gripper stays steady with the motors running. If it twitches then,
  look for stray `R` lines in the car's reports: that would be noise on pin D2.

**Follow line and the new page (the `follow-line` branch): nothing checked on the car**

State on 6 December 2026. The code has not been loaded onto either board.

| What | State |
|---|---|
| Both programs build | Done (on a computer). |
| Three review rounds | Done. See [008](008-review-record.md). |
| The page in a browser against a pretend car: 624 checks | Done, Chromium only. `tools/page-tests/`. |
| The car program against a pretend bus and clock: 114 checks | Done. `tools/host-sim/`. |
| The module's decision code on a computer: 33 checks | Done. `tools/host-sim/`. |
| E1. The line sensor answers at `0x78` and its bits are the right way round | NOT DONE YET |
| E2. Wheels in the air: start, steering, line lost, obstacle, blind, all dark, lifted | NOT DONE YET |
| E3. Table edge and crossing | NOT DONE YET |
| E4. The new page on a real phone, iPhone and Android; all of section B again | NOT DONE YET |
| E5. Follow line on the floor | NOT DONE YET |
| The `Y` write reaching the real module; the reason shown on the page | NOT DONE YET |
| The module's new code in its real tasks, with real Wi-Fi | NOT DONE YET |
| Two real phones with the new page ("Another phone is driving") | NOT DONE YET |
| Old browsers (iOS 12 to 14): only the fallbacks in the source were checked | NOT DONE YET |

## Known limits

Found in review or while writing this, judged acceptable for now, and left as they
are. Know them before you rely on the car.

**What the phone rules do not cover**

- **The car's own USB cable and Bluetooth radio.** Commands that reach the car that
  way (the Mac control panel, `tools/carread.py`) skip the module, so the speed cap,
  the STOP count and the one-driver rule do not apply to them. A program repeating
  drive commands over USB can override a phone's stop. The car's 0.5 s watchdog and
  the avoid brake still apply. The Mac panel's slider goes to 100 %.
- **Settings.** Any phone can change the avoid brake, light, gripper or trim, or take
  a photo, at any time, even while another phone is driving. A second phone can
  switch the avoid brake off.

**The avoid brake**

- It is **off** each time the car is switched on.
- It can come **late**: the 20 cm is judged on the average of the last three
  readings, taken four times a second. That is up to about 0.75 s.
- It does not act in the wheel test.
- Hiwonder's sensor filter averages "nothing in range" in as if it were a distance,
  so with the avoid brake on the car can brake once for no reason.

**Self-driving**

- It backs up for 0.6 s without being able to see behind it.
- The hand signal can start it by accident: anything that stays closer than 8 cm to
  the sensor for 2 seconds and then moves away.
- In a very large empty room (nothing within 4 m) it stops itself after 0.6 s.
- The battery is checked once, at the end of the countdown, not during the run.

**The page**

- A slow swipe that starts on the drive pad can count as a press.
- On very slow Wi-Fi, the 0.4 s "one driver" window can lapse between two commands,
  and a second phone could get a command in.
- Reloading the page while holding a button: no stop is sent, the watchdog stops the car.
- Two tabs of the page on one phone: the older tab's presses are refused. It only
  says "Let go, then press again.", which does not help. Close the older tab.
- A button press that interrupts a photo download loses that photo. Take another.
- The light and the gripper are not read back from the car, so the page can show the
  wrong state for them after a reload.
- Holding a gripper button drives the servo to its end stop and keeps pushing.

**The link**

- A command is removed when the car asks for it, not when the car confirms it. One
  failed read loses that command. Stops are sent three times for this reason.
- There is no checksum on the commands between the module and the car.
- The USB test command `DRIVE` ignores the STOP count. It is for the bench only.

**Follow line** (on the `follow-line` branch; from the review, not from the car)

- **The line sensor's address and bit order come from Hiwonder's lesson material.**
  They have not been confirmed on this car. Check E1 first.
- **The 0.3 s all-dark time is a guess until it is measured.** It has to be long
  enough for a crossing and short enough for a table edge. All four dark: straight on
  at 20 % for at most 0.3 s. A wider crossing ends the run, which is safe.
- **Do not rely on it at a drop.** The line sensor is not a cliff sensor. The edge
  stop is a side effect of "all four dark", and it is untested.
- The obstacle stop looks straight ahead only, like the sensor. Something low on the
  line, or beside the car on a bend, is not seen.
- Nothing within 4 m counts as "clear", so it keeps going when it faces open floor.
- The battery is checked once, at the end of the 3-second check, not during the run.
- A run started at the car (USB or radio) is not tied to a phone. It ends by its own
  rules, after 3 minutes at most.
- The reason for a stop reaches the page only when both boards have the new programs.
- The speeds (28 %, 20 %, turn 14 and 30) and `LINE_SIDE` are first values. Expect to
  tune them on the track.

**The new page**

- Tried in headless Chromium only. Safari, real fingers and real Wi-Fi delay are
  untried.
- When the phone loses the Wi-Fi completely, the mode buttons keep their last look.
  The strip says "No car" and the arrows dim.
- An older module answers `/l` with "not found". The browser cannot tell that from
  a lost answer. So the page decides from the status whether the module has Follow
  line, and sends no `/l` to one that has not.

The complete lists, point by point, are in
[review/round1-4-fixes.md](review/round1-4-fixes.md) and
[review/round3-changes.md](review/round3-changes.md). For Follow line and the new
page: [review/follow-line-1-review.md](review/follow-line-1-review.md),
[review/follow-line-2-review.md](review/follow-line-2-review.md) and
[review/follow-line-3-final-check.md](review/follow-line-3-final-check.md).

## If you change the code

Any change to `car_control`, `robot_wifi.ino` or `page.h` can undo a rule in the table
above. So: review before it goes on the car, bench first, wheels in the air second,
floor last. [CONTRIBUTING.md](../CONTRIBUTING.md) has the working rules.
