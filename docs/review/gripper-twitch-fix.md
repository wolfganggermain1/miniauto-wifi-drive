# Claw (gripper servo) twitch fix: review file

File under review: car_control/car_control.ino (current working file)
Previous, reviewed version running on the car: car_control/car_control.ino.bak-20261205-clawfix

## Observed on the car
The gripper servo (pin 5, Servo library, `claw`) opens and closes with the battery on, but gives a small jerk again and again, except at the fully open end where there is no jerk.

## Version 1 of the fix (what the Finder reviewed)
A blocking wait `waitForServoGap()` inside `BothOut::write()` before `radio.write(c)`: wait until 5000 <= TCNT1 <= 37600 (6 ms escape).

## Finder's report on version 1

Checks that passed: the diagnosis (SoftwareSerial::write keeps interrupts off for the start bit and 8 data bits = about 938 us = 1875 Timer1 ticks; the Servo interrupt lowers the pin only when its compare fires, so a held-up interrupt lengthens the pulse: matches "jerk towards open, none at the fully open end"); the Timer1 cycle (longest pulse (2400 - 2) x 2 = 4796 ticks, then the library waits until 40000; lower edge 5000 leaves about 204 ticks = 102 us); reading TCNT1 with interrupts off is correct; before `claw.attach` nothing waits; the 6 ms escape cannot hang; the forward declaration is legal; RAM negligible.

Issues:
- F1. MEDIUM: longer wheel freeze on every report. The T line is about 13-17 bytes (not 22). Before: about 13.5-17.7 ms of blocking. After v1: plus 0-3.7 ms typically, worst about 24 ms for 17 bytes; the R line (about 33 bytes) from about 34 ms to about 41 ms. The wheels' software PWM (period 20 ms) is frozen the whole time: about 20-50 % worse than before.
- F2. LOW: the 37600 upper limit costs more than needed. A byte whose interrupt-off time covers the compare at 40000 only delays the pulse START; the interrupt then resets TCNT1 and sets the end relative to the new zero, so the pulse width is unchanged. The real danger near the top is only: the check passes, then the start interrupt fires before cli(). A limit around 39800 would cut the worst gap from 3.7 ms to about 2.6 ms.
- F3. LOW: the wait loop spins without driving the wheels.
- F4. LOW/MEDIUM: another jerk source remains: the radio's receive side. `radio.begin()` enables the pin-change interrupt on D2; any falling edge on D2 runs the receive code for about 1 ms with interrupts off, which the gap check does not cover. D2 is jumpered to a Bluetooth module whose transmit pin is dead; it may float or pick up motor noise. The `R` count shows whether bytes arrive.
- F5. LOW: self-driving reacts up to 6-8 ms later (S line and brake check wait behind the report).
- F6. LOW: possible jerks from supply dips if the servo shares the motor battery.
- F7. LOW: the brief's numbers were off (T line about 15 bytes, interrupt-off time 938 us).
- F8. LOW: the 204-tick margin assumes no other interrupt runs longer than about 100 us.
- F9. LOW: not compiled yet at the time of the review.

## Version 2 (the CURRENT file): what the author changed in answer

- No blocking wait any more. `BothOut::write()` sends the byte to hardware Serial at once and puts it in a 64-byte ring buffer `radioQ` (`radioHead`, `radioCount`); if the buffer is full the radio copy of that byte is dropped (USB still gets it).
- `radioPump()` is called once at the top of every `loop()` pass: if a byte is waiting and `servoGap()` is true, it sends ONE byte with `radio.write()`.
- `servoGap()`: true if no servo is attached, else reads TCNT1 with interrupts off and returns `t >= 5000 && t <= 39800`.
- Intended effect: no radio byte can cover the end of the servo pulse; and a report no longer holds loop() for 15 ms: at most one 0.94 ms byte per pass, so the wheels' software PWM is serviced between bytes (better than before the fix).
- Compiles: 17,426 bytes of program, 826 bytes of RAM (40 %), 1,222 bytes free.
- Bench evidence on D2 (F4): with the previous version on the car today, the car's R diagnostic (which counts every byte received on USB and on the radio pin) printed no R line at all while idle, so no stray bytes are arriving on D2.
- Not addressed: F6 (supply), F8 (margin assumption).

## Adversary's report on version 2

Verdict: fit to flash; one new LOW defect.
Evidence: a byte running over the 40000 compare only delays the next pulse start (the Servo ISR sets TCNT1 = 0 first, then the end at TCNT1 + ticks): pulse width unchanged. Lower edge 5000: the longest pulse ends by about 4,810 ticks; servoGap() runs with interrupts on, so if TCNT1 reads >= 5000 the end interrupt has already run. radioPump() is the first line of loop(), before the only early return; a pass takes 0.5-1 ms plus at most one byte, about 10 ms worst case (three Wire timeouts): drains at least ~400 bytes/s against at most ~100 bytes/s of output. All Wire calls are synchronous, so no I2C transfer is in flight when radioPump() runs (as before). USB receive: a 938 us blackout is shorter than one 1.04 ms character and the UART has a 2-byte buffer: nothing lost; fewer blackouts in a row than before. Timer0: 938 us is under the 1024 us overflow period. tone() uses Timer2. Wheel PWM: edges now jitter by up to 1-2 ms for 15-50 passes after a report, instead of freezing about 16 ms: better. Ring buffer arithmetic safe; no interrupt touches the queue. Setup prints (26-28 bytes) fit.

F1 NO LONGER APPLIES; F2 NO LONGER APPLIES; F3 NO LONGER APPLIES; F4 STILL APPLIES (narrowed: "no R line at idle" was not tested with the motors running); F5 NO LONGER APPLIES; F6 STILL APPLIES (hardware); F7 NO LONGER APPLIES; F8 NO LONGER APPLIES (folds into F4); F9 NO LONGER APPLIES.

New defect A1 (LOW): on a full queue the rest of the bytes printed in that pass are dropped, including the line end; the Mac bridge then sees a cut-off line joined to the next. Needs at least 65 bytes printed in one pass (e.g. T up to 17 + R up to 32 + S + S + B up to 7 = 66). Fix: make the queue 128 bytes.
Bench note: bytes now go out one per pass with gaps of 0.5-3 ms; the Mac bridge must rebuild lines by newline.

## Author's answer
A1: `radioQ` is now 128 bytes (compiles; RAM figure below). Nothing else changed.
