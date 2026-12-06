# Follow line and the new page: review round 2

6 December 2026. A second review, of the fixes made after
[round 1](follow-line-1-review.md). One finder, an adversary, a referee. This is a
summary of their reports and the fix report. The numbers (R1, R2 ...) are the ones in
the code comments (`review 2 fix R1`).

## Counts

**19** points raised. The referee ruled **12 real**: no critical, 2 medium, 10 low
(3 of the low ones are about the tests). 7 false alarms.

## Medium

| # | Found | Fix |
|---|---|---|
| R1 | The round-1 STOP fix made STOP slower in one case: pressed while a setting (gripper, light, trim) was in flight, it left about 300 ms late. | A STOP pressed while any other request is in flight goes out as the very next request with no pause. Measured against the pretend module: 2 to 9 ms after the press. |
| R2 | Round 1 made the car stand still while all four probes were dark, so every crossing ended the run. That removed something that had worked. | All four dark: straight on at 20 %, no turn, for at most 0.3 s, then the run ends with the wheels still. The holds for something in front, no distance reading and a failed read still win. |

## Low

| # | Found | Fix |
|---|---|---|
| R3 | A gripper, light or trim request cut short by a STOP was sent again after the STOP. | A cut request is not sent again. (The final check changed this for light and trim, see F3.) |
| R4 | With the avoid brake on, its slower averaged reading could hold the car's speed for half a second while the turn still ran. | The same test holds the turn too, also in the one pass where the reading is updated. |
| R6 | The `Y` write was marked as sent before it had succeeded, and the last "nothing to say" went only once. | It counts as sent only when the module takes it. A refused one is tried again 25 ms later. The last "nothing to say" is repeated for about a second. |
| R7 | Before the first fresh readings the page did not yet know whether the module had Follow line, and could send `/l` to one that had not. | The page knows from the first status answer. The second half of the ruling ("treat a not-found answer as done") could not be done: the browser reports it as a lost answer. With the first half in place, no `/l` goes to such a module. |
| R8 | A module restart could make the page announce the end of a run that never happened. | A run counts only if the run counter went up, and a restart clears the page's count. |
| R11 | "The Wi-Fi restarted" was guessed from a big jump in the STOP count, which many STOP presses can also cause. | The module sends `boot`, a random number chosen at each start. The page says "restarted" only when it changes. The old guess stays for a module without `boot`. |
| R14 | One page variable was no longer read. | Removed. (It was created and orphaned by this change.) |
| R16 (tests) | The module's new code had only been built and read, never run. | A host test copies the decision code out of `robot_wifi.ino` word for word and runs it on a computer: 33 checks. `tools/host-sim/`. |
| R17 (tests) | The pretend module refused a start without first reporting "following" for the 3-second check, as the car does. | It reports it. |
| R19 (tests) | No test pressed STOP with a setting in flight, and the time allowed was loose enough to hide R1. | Tests for every kind of request in flight, with a 100 ms limit. |

## False alarms

R5, R9, R10, R12, R13, R15, R18.

## Tests after the fixes

Car program: 105 checks, all passed (the same checks on the code before the fixes:
7 failed). Module host test: 33, all passed. Page: 624, all passed (the new and
changed checks on the page before the fixes: 37 of 180 failed).

## Not tested

The car. The module's code in its real tasks and web server. Safari and real phones.
A real older module's "not found" answer.
