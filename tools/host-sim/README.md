# Host tests: the two programs, run on a computer

These run the real code of both boards on a computer, with no board and no car. They
came out of the review of the Follow line change
([docs/009](../../docs/009-follow-line-and-new-page.md)). They prove what the code
decides. They do not prove anything about the real car, its sensors or its timing.

## Run them

```
sh tools/host-sim/run.sh
```

Both parts end with a line like `114 checks, 0 failed`. A failed check prints `FAIL:`
and what it expected.

You need:

- `arduino-cli` with the `arduino:avr` core and the Servo library (the same set-up as
  [docs/003](../../docs/003-build-and-flash.md)). It is only used to turn
  `car_control.ino` into plain C++; nothing is built for the board or uploaded.
- A C++17 compiler (`c++`; set `CXX` to use another).
- `python3`.

Built files go into a new temp folder (set `OUT` to choose one). Nothing is written
into the repository.

## What is here

| Path | What it is |
|---|---|
| `uno/main.cpp` | The checks for the car program. It includes the whole of `car_control.ino` and calls its `loop()` again and again against a pretend clock. |
| `uno/stub/` | Small stand-ins for `Arduino.h`, `Wire.h`, `Servo.h`, `EEPROM.h` and `SoftwareSerial.h`. `Wire.h` is a pretend sensor bus with the ultrasonic sensor (0x77), the module (0x55) and the line sensor (0x78) on it. It adds bus time to the clock and can refuse a write. |
| `module/extract.py` | Copies the link and web decision code out of `robot_wifi.ino`, word for word. The sketch itself is not changed for the test. |
| `module/esp_stub.h`, `module/main.cpp` | Stand-ins for the ESP32 parts that code touches, and the checks. |

The car program's real `Ultrasound.cpp` is built in from `car_control/`.

## What they cover

**Car program (114 checks):** the line sensor missing; the 3-second check with three
beeps; the steering table; line lost; sharp corners; the two outer probes alone; all
four probes dark (crossing, end mark, lifted car, flicker at an edge); failed reads;
something in front with the avoid brake off and on; the distance sensor silent; every
way a run stops, with its reason; the 7-byte report unchanged; no line read and no
`Y` write ever sharing a pass of `loop()` with another transfer.

**Module (33 checks):** the 5-second rule with and without the `Y` write; the run
counter; `why`, `drv` and `boot` in the status answer; a stop of one mode cancelling
a waiting start of the other; the red STOP cancelling a waiting start; a start going
stale; the longest status answer fitting its buffer.

## Limits, said plainly

- The clock, the bus and the sensors are pretend. Real tape, real light, a real foot
  and real bus timing are bench checks ([docs/005](../../docs/005-safety-and-testing.md)).
- The module test runs the decision functions one after another on one thread. On
  the real module they run in separate tasks with locks, a web server and Wi-Fi.
- Tried on macOS with clang only.
- If you change how `robot_wifi.ino` is laid out, `extract.py` may stop finding its
  start and end lines. It says which one it could not find.
