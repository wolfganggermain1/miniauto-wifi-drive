# 008 Review record

The first, simple phone build was loaded and driven without a review. Before the full
phone build (the one on the car now) went on, the owner asked for a code review, and
it had to pass. This page is the short record. The working papers are in
[review/](review/).

## How the review works

The code was written by an AI model, so it was reviewed by three more, each with a
different job and a reason to disagree with the others:

1. **Finders** read the code and list everything that could be wrong. They are
   rewarded for finding more, so they over-report.
2. **An adversary** tries to disprove each finding. A wrong dismissal costs it double.
3. **A referee** reads both sides and rules on each point.

What survives all three is close to the truth. Fix, then go round again until the
referee passes it.

The reviewers were told what mattered most: a stop must always win, nothing may move
unexpectedly, the two programs must agree on the link, and nothing may lock the
sensor bus the two boards share.

## Round 1

Four finders raised **90** points. The referee ruled **70 real** and 20 false alarms.

| Severity | Count |
|---|---|
| Critical | 1 |
| Medium | 11 |
| Low | 58 |

**The critical one:** a STOP from a second phone did not hold. All phones shared one
command counter, so the first phone's next "go" could overwrite a teacher's STOP
within 0.15 s. Fixed by giving each phone its own counter, making STOP its own
request, and the STOP count that every "go" must carry (see [004](004-how-it-works.md)).

**The medium ones, and what was done:**

| Found | Fix |
|---|---|
| Waiting commands and settings never expired. | No queue any more. Every kind has an age limit; stops never expire. |
| After a cut-off read the car could be given a stale answer. | The module empties its send buffer before each answer. |
| "Stop self-driving" was sent only once. | STOP and "stop self-driving" are repeated until answered (up to 60 tries; then the page says to use the switch). |
| A photo download could block the web server. | The photo is fetched only when nothing else is waiting, and a press cuts it short. (Round 3 later split the server in two.) |
| A cut-off transfer could hold the shared bus for about 2 s. | The module restarts its side of the bus after 0.3 s of silence. |
| A swipe to scroll could drive the car. | A press counts only after 90 ms with the finger still. |
| The drive pad jumped when a line of text wrapped. | Fixed-height readouts. |
| The avoid brake let the car go when the sensor read nothing. | No reading now counts as "brake" when the avoid brake is on. (That it can react up to 0.75 s late was there before and was left.) |
| A half-received command could be run. | Only a complete command from one read is run. |
| Self-driving carried on when the phone link was lost. | A phone-started run stops when the module goes quiet. |
| The hand signal can start self-driving by accident. | Left as it is: it is a wanted feature. Noted in [006](006-troubleshooting.md). |

## Round 2

Two finders went over the fixed code and raised 35 points. Nothing critical. The
adversary disproved 4. Four mattered most:

| Found | Fix |
|---|---|
| A press that began just before a STOP could count just after it. | The STOP count is taken when the finger lands, and STOP cancels a waiting press. |
| A phone whose address could not be read was treated as "no driver". | Such a request can stop the car but never move it. |
| Start taps stacked up on slow Wi-Fi could restart self-driving after the user had taken over. | At most one start ever waits, and taking over removes it. |
| Phone-started self-driving was not tied to the phone. | The 5-second rule: no phone in touch, the run stops. |

The referee's ruling was **not yet**, for two reasons: the new 5-second rule also
cancelled runs started by hand (a flag was left set), and a slow download on one
phone could still delay another phone's STOP.

## Round 3

Both fixed: the flag is cleared when a run ends and when a run is started by hand,
and the web server became two (page and photo on one, commands on the other).
A few small points from round 2 were tidied at the same time.

**Ruling: pass.** No critical or medium point open. The reviewed code was loaded onto
both boards on 5 December 2026 and passed the bench checks in [005](005-safety-and-testing.md).

The points that were left as they are, on purpose, are described in
[005](005-safety-and-testing.md) under "Known limits". The complete lists are in
[review/round1-4-fixes.md](review/round1-4-fixes.md) and
[review/round3-changes.md](review/round3-changes.md).

## The gripper twitch (found on the car, after the review)

With the battery on, the gripper gave a small jerk again and again, but never when
fully open. That pattern was the clue. The car sent each report to the Bluetooth
radio with interrupts switched off for almost a millisecond per byte. When that
covered the end of the servo's pulse, the pulse came out too long, which pushes the
gripper toward "open". At fully open there is nowhere further to go.

The first fix made the car wait for a safe moment before each byte. Its own short
review ruled that out: the wait froze the wheels' power pulses for longer than
before. The second fix puts radio bytes in a queue and sends one per pass of the
main loop, only in the quiet part of the servo's cycle. That passed (one small
point: the queue was made bigger so a long line cannot be cut). Loaded, checked,
and confirmed on the car: the twitch is gone. A side benefit: reports no longer
hold up the main loop, so the wheels run more smoothly.

## Follow line and the new phone page (6 December 2026)

The next change was reviewed the same way **before** anything was loaded: a Follow
line mode, and a redesigned phone page. It is on the `follow-line` branch.
**It has not been loaded onto the car.** [009](009-follow-line-and-new-page.md) says
what it is and how to try it.

### Round 1

Three finders (one each for the car program, the module program and the page) raised
**59** points. The referee ruled **31 real**, 5 more true but about the tests and
documents, and 23 false alarms.

| Severity | Count |
|---|---|
| Critical | 1 |
| Medium | 6 |
| Low | 24 |

**The critical one:** the red STOP could be held back. The change added "stop Follow
line" as a second urgent request, and the page retried the first urgent request up to
60 times before sending the next. A failing "stop Follow line" could delay a STOP by
7 to 50 seconds. Fixed: STOP always goes to the front and cuts short whatever is in
flight.

**The medium ones, and what was done:**

| Found | Fix |
|---|---|
| Follow line never looked at the distance sensor. | Under 20 cm in front the wheels stop at once, avoid brake on or off. Not clear after 1 s: the run ends. Blind for 0.6 s: the run ends. |
| A right-angle corner ended the run as "line lost". | The car remembers which side the line went. |
| A red "Stopped." stayed up while a child was driving again. | Pressing an arrow clears it. |
| "Stopped." was shown when the car was not answering the module. | "STOP not confirmed: use the car's switch." |
| "Could not reach the car" stayed red for good. | It clears when the car answers again. |
| Held sideways on a narrow phone, the page was wider than the screen. | The layout shrinks to fit. |

Among the low ones: Follow line now warns with three beeps over three seconds like
self-driving (it had one beep); a failed sensor read holds the wheels instead of
making the car spin; and the car now says why a run ended.

### Round 2

A finder went over the fixes and raised **19** points. **12 real**: nothing
critical, 2 medium, 10 low (3 of them about the tests).

| Found | Fix |
|---|---|
| The round-1 STOP fix made STOP about 300 ms late when a setting was in flight. | STOP is the very next request, with no pause. |
| Round 1 made the car stand still on all-dark, so every crossing ended the run. | All four probes dark: straight on at 20 %, no turn, for at most 0.3 s. |

One low ruling was done only in part, and the record says so (R7 in
[review/follow-line-2-review.md](review/follow-line-2-review.md)). Round 2 also asked
for the module's new code to be run, not only read. It now runs on a computer.

### The final check

A separate check then looked only for side effects of the round-2 fixes and found
**3 low** ones: a flicker case at a table edge that could let the car creep on,
"Braking" not shown while the brake held a following car, and a light or trim change
lost when a STOP cut it short. All three fixed.

**Ruling: passed for a bench trial.** No critical or medium point open. **Not
loaded.** One point was left for the bench on purpose (A20): whether 0.3 s of
all-dark is long enough for a crossing and short enough for a table edge. Only the
car can answer that.

### What was tested, and on what

| Test | Result | It proves |
|---|---|---|
| Both programs build | Yes | They build. |
| The page in headless Chromium against a pretend module (`tools/page-tests/`) | 624 checks, 0 failed | What the page sends and shows. Not Safari, not a phone. |
| The car program against a pretend bus and clock (`tools/host-sim/`) | 114 checks, 0 failed | What the car program decides. Not the sensors, not the wheels. |
| The module's decision code on a computer (`tools/host-sim/`) | 33 checks, 0 failed | What the module decides. Not its tasks, web server or Wi-Fi. |
| Anything on the car, a real phone, or Safari | **Not done** | |

The line sensor's address and bit order come from Hiwonder's lesson material and have
not been confirmed on this car. Every hardware check is listed in
[005](005-safety-and-testing.md), section E, marked NOT DONE YET.

The papers: [review/follow-line-1-review.md](review/follow-line-1-review.md),
[review/follow-line-2-review.md](review/follow-line-2-review.md),
[review/follow-line-3-final-check.md](review/follow-line-3-final-check.md).

## What the review did not do

It read code. It did not drive the car. Everything it could not prove from the code
became a hardware check in [005](005-safety-and-testing.md), and several of those
are still open. A pass means "nothing known is wrong", not "nothing is wrong".
